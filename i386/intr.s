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
#   intr_syscall     int $0x99, system call     -> c_intr_syscall(regs)
#   intr_gp          #GP, general protection    -> c_intr_fault(13, ...)
#   intr_pf          #PF, page fault            -> c_intr_fault(14, ...)
#   intr_unexpected  every other vector         -> c_intr_unexpected()
#
# IRQ 0 and the system call leave through intr_return (RESTORE_ALL + iret).
# start_task() enters a task for the first time through the same path.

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
	jmp	intr_return

# --- int $0x99: system call -------------------------------------------------#
# The user task left the function code in EAX and the arguments in
# EBX, ECX, EDX, ESI, EDI (lib/lib.c).  SAVE_ALL has stored all of them in
# the pt_regs frame, so the C side reads them from there, and the return
# value it writes to regs->eax is what RESTORE_ALL pops into EAX.
.globl intr_syscall
intr_syscall:
	SAVE_ALL
	pushl	%esp			# arg: struct pt_regs *regs (= ESP after SAVE_ALL)
	call	c_intr_syscall
	addl	$4, %esp		# drop the argument
	jmp	intr_return

# --- Common return path -----------------------------------------------------#
# ESP points at a pt_regs frame.  RESTORE_ALL pops the registers, then iret
# pops EIP, CS and EFLAGS -- and, when CS is a ring 3 selector, ESP and SS
# as well, which switches back to the user stack and to ring 3.
intr_return:
	RESTORE_ALL
	iret

# --- start_task(frame) ------------------------------------------------------#
# Start a task that has never run.  frame points at a pt_regs frame the
# caller filled in by hand (user CS/SS/DS/ES selectors, entry EIP, user
# ESP, EFLAGS with IF=1).  Loading ESP with it makes the stack look exactly
# as if the task had been interrupted at its entry point, so the normal
# return path "resumes" it there, in ring 3.
#
#   stack on entry:  ESP+0 return address (never used), ESP+4 frame
.globl start_task
start_task:
	movl	4(%esp), %esp		# ESP = frame
	jmp	intr_return		# RESTORE_ALL + iret into the task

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

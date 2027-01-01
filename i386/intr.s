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
#   intr_irq1        IRQ 1, keyboard            -> c_intr_irq1()
#   intr_apic_timer  APIC timer (both CPUs)     -> c_intr_apic_timer()
#   intr_syscall     int $0x99, system call     -> c_intr_syscall(regs)
#   intr_gp          #GP, general protection    -> c_intr_fault(13, ...)
#   intr_pf          #PF, page fault            -> c_intr_fault(14, ...)
#   intr_unexpected  every other vector         -> c_intr_unexpected()
#
# The IRQs and the system call leave through intr_return, which is where a
# context switch happens.  start_task() enters the first task through the
# second half of the same path (intr_resume).
#
# The kernel lock (smp.c): each of those entries takes it right after
# SAVE_ALL, and intr_resume drops it just before RESTORE_ALL, so the whole
# time between -- the C handler and switch_task -- runs on one CPU at a time.
# The exception entries do not take it: they only print and halt.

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
	call	kernel_lock
	call	c_intr_irq0		# count the tick, send EOI to the PIC
	jmp	intr_return

# --- IRQ 1: keyboard --------------------------------------------------------#
.globl intr_irq1
intr_irq1:
	SAVE_ALL
	call	kernel_lock
	call	c_intr_irq1		# read the key, send EOI to the PIC
	jmp	intr_return

# --- APIC timer (CPU 0 and CPU 1) ------------------------------------------#
.globl intr_apic_timer
intr_apic_timer:
	SAVE_ALL
	call	kernel_lock
	call	c_intr_apic_timer	# EOI to the Local APIC
	jmp	intr_return		# ...and let switch_task look for work

# --- int $0x99: system call -------------------------------------------------#
# The user task left the function code in EAX and the arguments in
# EBX, ECX, EDX, ESI, EDI (lib/lib.c).  SAVE_ALL has stored all of them in
# the pt_regs frame, so the C side reads them from there, and the return
# value it writes to regs->eax is what RESTORE_ALL pops into EAX.
.globl intr_syscall
intr_syscall:
	SAVE_ALL
	call	kernel_lock
	pushl	%esp			# arg: struct pt_regs *regs (= ESP after SAVE_ALL)
	call	c_intr_syscall
	addl	$4, %esp		# drop the argument
	jmp	intr_return

# --- Common return path and context switch ---------------------------------#
# On entry ESP points at the pt_regs frame of the task that entered the
# kernel.  switch_task(frame) (proc.c) returns the frame to resume: the same
# one, or, if the scheduler chose another task, that task's frame, saved on
# its own kernel stack when it last entered the kernel.
#
#   task A's kernel stack            task B's kernel stack
#   ┌──────────────┐                 ┌──────────────┐
#   │ A's pt_regs  │ ◀─ ESP now      │ B's pt_regs  │ ◀─ tsk[B].kern_esp
#   └──────────────┘                 └──────────────┘
#          │  movl %eax, %esp  (EAX = switch_task's return value)
#          ▼
#   RESTORE_ALL + iret pop B's registers: B continues where it stopped.
#
# A's frame stays where it is; switch_task stored its address in
# tsk[A].kern_esp so that A can be resumed the same way later.
intr_return:
	pushl	%esp			# arg: this task's frame (= ESP before the push)
	call	switch_task		# EAX = frame to resume
	movl	%eax, %esp		# switch kernel stacks (drops the pushed arg too)

# Drop the kernel lock only now, when ESP is already on the task to resume.
# From this point the other CPU may change the frame of the task we left
# (release_wait writes its EAX), so we must no longer be standing on it.
# The call pushes its return address below the frame; that is free space.
#
# RESTORE_ALL pops the registers, then iret pops EIP, CS and EFLAGS -- and,
# because CS is a ring 3 selector, ESP and SS as well, which switches back to
# the task's user stack and to ring 3.
intr_resume:
	call	kernel_unlock
	RESTORE_ALL
	iret

# --- start_task(frame) ------------------------------------------------------#
# Leave main() and enter the first task on this CPU.  frame is a pt_regs
# frame built by proc_setup() (user CS/SS/DS/ES selectors, entry EIP, user
# ESP, EFLAGS with IF=1).  Loading ESP with it makes the stack look exactly
# as if the task had been interrupted at its entry point, so the second
# half of the return path "resumes" it there, in ring 3.
#
#   stack on entry:  ESP+0 return address (never used), ESP+4 frame
.globl start_task
start_task:
	movl	4(%esp), %esp		# ESP = frame
	jmp	intr_resume		# unlock, RESTORE_ALL + iret into the task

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

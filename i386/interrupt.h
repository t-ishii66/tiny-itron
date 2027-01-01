/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* interrupt.h -- IDT, PIC (i8259) and PIT (i8254)                        */

#ifndef _INTERRUPT_H
#define _INTERRUPT_H

/* Register frame built on the kernel stack by SAVE_ALL (intr.s) on top  */
/* of what the CPU pushes.  Field order = lowest address first.          */
struct pt_regs {
	unsigned long	es, ds;				/* SAVE_ALL */
	unsigned long	edi, esi, ebp, ebx, edx, ecx, eax;	/* SAVE_ALL */
	unsigned long	eip, cs, eflags;		/* CPU */
	unsigned long	esp, ss;		/* CPU, from ring 3 only */
};

/* Vectors the PIC uses for IRQ 0-7 (master) and IRQ 8-15 (slave).       */
/* Any values >= 32 work (0-31 are reserved for CPU exceptions); these   */
/* are the ones v0.0.1 used.                                             */
#define VECT_IRQ0	0x80
#define VECT_IRQ8	0x90

/* Vector of the system call (int $0x99).  Any free vector would do;     */
/* this is the one v0.0.1 used.                                          */
#define VECT_SYSCALL	0x99

#define HZ		60	/* PIT interrupts per second (~16.7 ms/tick) */

extern volatile unsigned long timer_ticks;

void key_intr(void);		/* keyboard.c */

void idt_init(void);
void idt_load(void);
void tss_init(int cpu);
void tss_set_esp0(int cpu, unsigned long esp0);
void pic_init(void);
void pit_init(void);
void irq_unmask(int irq);

#endif

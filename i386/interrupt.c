/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* interrupt.c -- IDT, PIC (i8259), PIT (i8254) and their C handlers      */
/*                                                                        */
/* Path of a timer interrupt:                                             */
/*                                                                        */
/*   PIT ──IRQ 0──▶ PIC ──vector 0x80──▶ CPU ──IDT[0x80]──▶ intr_irq0     */
/*   (intr.s) ──▶ c_intr_irq0() ──▶ EOI to the PIC ──▶ iret               */

#include "x86.h"
#include "video.h"
#include "interrupt.h"

/* Entry points in intr.s */
void intr_irq0(void);
void intr_gp(void);
void intr_pf(void);
void intr_unexpected(void);

/* === IDT ============================================================== */

/* One IDT entry ("gate").  The CPU reads the handler address split into  */
/* two halves around the selector and type fields.                        */
struct gate {
	unsigned short	offset_low;	/* handler address bits 0-15 */
	unsigned short	selector;	/* code segment to run the handler in */
	unsigned char	zero;		/* must be 0 */
	unsigned char	type;		/* gate type and DPL, see below */
	unsigned short	offset_high;	/* handler address bits 16-31 */
};

/* 0x8E = present (0x80) | DPL 0 (0x00) | 32-bit interrupt gate (0x0E).   */
/* An interrupt gate clears EFLAGS.IF on entry, so a handler is never     */
/* interrupted by another IRQ while it runs.                              */
#define GATE_KERNEL	0x8e

/* 256 = every vector the CPU can deliver. */
static struct gate idt[256];

static void
set_gate(int vector, void (*handler)(void), unsigned char type)
{
	unsigned long	addr = (unsigned long)handler;

	idt[vector].offset_low = addr & 0xffff;
	idt[vector].selector = SEL_KCODE;
	idt[vector].zero = 0;
	idt[vector].type = type;
	idt[vector].offset_high = addr >> 16;
}

/* idt_init -- fill the IDT and load it into the CPU (lidt).             */
void
idt_init(void)
{
	/* lidt takes a 6-byte operand: 16-bit limit, 32-bit base.  packed  */
	/* stops the compiler from inserting 2 padding bytes after limit.   */
	struct {
		unsigned short	limit;
		unsigned long	base;
	} __attribute__((packed)) idtr;
	int	i;

	for (i = 0; i < 256; i++)
		set_gate(i, intr_unexpected, GATE_KERNEL);
	set_gate(13, intr_gp, GATE_KERNEL);		/* #GP */
	set_gate(14, intr_pf, GATE_KERNEL);		/* #PF */
	set_gate(VECT_IRQ0, intr_irq0, GATE_KERNEL);	/* PIT */

	idtr.limit = sizeof(idt) - 1;
	idtr.base = (unsigned long)idt;
	__asm__ volatile ("lidt %0" : : "m"(idtr));
}

/* === PIC (i8259) ====================================================== */
/*                                                                        */
/* Two 8259 chips turn device IRQ lines into CPU vectors.  The slave's    */
/* output is wired to the master's IRQ 2 input:                           */
/*                                                                        */
/*   IRQ 0-7  ──▶ master (ports 0x20/0x21) ──▶ CPU                        */
/*   IRQ 8-15 ──▶ slave  (ports 0xA0/0xA1) ──▶ master IRQ 2               */
/*                                                                        */
/* This kernel only uses IRQ 0 (PIT) and IRQ 1 (keyboard).               */

#define PIC_MASTER_CMD	0x20
#define PIC_MASTER_DATA	0x21
#define PIC_SLAVE_CMD	0xa0
#define PIC_SLAVE_DATA	0xa1
#define PIC_EOI		0x20	/* "end of interrupt" command */

/* pic_init -- program both chips, then mask every IRQ.                  */
/* The four "initialization command words" must be sent in this order.  */
void
pic_init(void)
{
	outb(PIC_MASTER_CMD, 0x11);	/* ICW1: start init, ICW4 will follow */
	outb(PIC_MASTER_DATA, VECT_IRQ0); /* ICW2: IRQ 0 -> vector 0x80 */
	outb(PIC_MASTER_DATA, 0x04);	/* ICW3: slave is on IRQ 2 (bit 2) */
	outb(PIC_MASTER_DATA, 0x01);	/* ICW4: 8086 mode */

	outb(PIC_SLAVE_CMD, 0x11);	/* ICW1 */
	outb(PIC_SLAVE_DATA, VECT_IRQ8); /* ICW2: IRQ 8 -> vector 0x90 */
	outb(PIC_SLAVE_DATA, 0x02);	/* ICW3: my cascade number is 2 */
	outb(PIC_SLAVE_DATA, 0x01);	/* ICW4: 8086 mode */

	/* Data port writes after init set the mask register (OCW1):     */
	/* bit n = 1 blocks IRQ n.  Start with everything blocked; QEMU   */
	/* would otherwise leave all IRQs enabled.                        */
	outb(PIC_MASTER_DATA, 0xff);
	outb(PIC_SLAVE_DATA, 0xff);
}

/* irq_unmask -- allow IRQ n (0-7, master only) to reach the CPU.        */
void
irq_unmask(int irq)
{
	outb(PIC_MASTER_DATA, inb(PIC_MASTER_DATA) & ~(1 << irq));
}

/* === PIT (i8254) ====================================================== */
/*                                                                        */
/* Channel 0 of the PIT counts down from a reload value at 1,193,182 Hz   */
/* and raises IRQ 0 each time it reaches 0.  Reload = 1193182 / HZ =      */
/* 19886 gives HZ = 60 interrupts per second.                             */

#define PIT_INPUT_HZ	1193182
#define PIT_CHANNEL0	0x40
#define PIT_COMMAND	0x43

volatile unsigned long timer_ticks;	/* IRQ 0 count since boot */

void
pit_init(void)
{
	unsigned int	reload = PIT_INPUT_HZ / HZ;

	/* 0x36 = channel 0 | write low byte then high byte | mode 3     */
	/* (square wave, reloads automatically) | binary counting         */
	outb(PIT_COMMAND, 0x36);
	outb(PIT_CHANNEL0, reload & 0xff);
	outb(PIT_CHANNEL0, reload >> 8);
}

/* c_intr_irq0 -- PIT tick (called from intr_irq0 in intr.s).            */
void
c_intr_irq0(void)
{
	timer_ticks++;

	/* Tell the master PIC we are done.  Until it gets EOI it delivers */
	/* no further IRQ of this or lower priority.                       */
	outb(PIC_MASTER_CMD, PIC_EOI);
}

/* === Exceptions ======================================================= */

static void
halt_forever(void)
{
	for (;;)
		__asm__ volatile ("cli; hlt");
}

/* c_intr_fault -- #GP or #PF.  frame points at what the CPU pushed:     */
/*   frame[0] error code, frame[1] EIP, frame[2] CS.                     */
/* For #PF the CPU also stores the faulting address in CR2.              */
void
c_intr_fault(unsigned long vector, unsigned long *frame)
{
	unsigned long	cr2;

	if (vector == 13) {
		printk("\n#GP error=%x eip=%x cs=%x\n",
			frame[0], frame[1], frame[2]);
	} else {
		__asm__ volatile ("movl %%cr2, %0" : "=r"(cr2));
		printk("\n#PF address=%x error=%x eip=%x cs=%x\n",
			cr2, frame[0], frame[1], frame[2]);
	}
	halt_forever();
}

/* c_intr_unexpected -- any vector without its own handler.              */
void
c_intr_unexpected(void)
{
	printk("\nunexpected interrupt or exception\n");
	halt_forever();
}

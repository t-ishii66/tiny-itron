/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* interrupt.c -- IDT, TSS, PIC (i8259), PIT (i8254) and the C handlers   */
/*                                                                        */
/* Path of a timer interrupt:                                             */
/*                                                                        */
/*   PIT ──IRQ 0──▶ PIC ──vector 0x80──▶ CPU ──IDT[0x80]──▶ intr_irq0     */
/*   (intr.s) ──▶ c_intr_irq0() ──▶ EOI to the PIC ──▶ iret               */
/*                                                                        */
/* IRQ 1 (keyboard) takes the same path with vector 0x81 / intr_irq1.     */

#include "../kernel/kernel.h"
#include "x86.h"
#include "video.h"
#include "interrupt.h"
#include "smp.h"

ER_UINT syscall_dispatch(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3,
			 VP_INT a4, VP_INT a5);	/* kernel/syscall.c */

/* Entry points in intr.s */
void intr_irq0(void);
void intr_irq1(void);
void intr_apic_timer(void);
void intr_syscall(void);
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

/* 0xEE = the same with DPL 3.  The gate's DPL is the lowest privilege   */
/* allowed to reach it with an "int" instruction, so only the system     */
/* call vector gets DPL 3; a ring-3 "int" on any other vector is #GP.    */
#define GATE_USER	0xee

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

/* idt_init -- fill the IDT (CPU 0, once).  Both CPUs share it.         */
void
idt_init(void)
{
	int	i;

	for (i = 0; i < 256; i++)
		set_gate(i, intr_unexpected, GATE_KERNEL);
	set_gate(13, intr_gp, GATE_KERNEL);		/* #GP */
	set_gate(14, intr_pf, GATE_KERNEL);		/* #PF */
	set_gate(VECT_IRQ0, intr_irq0, GATE_KERNEL);	/* PIT */
	set_gate(VECT_IRQ0 + 1, intr_irq1, GATE_KERNEL);	/* keyboard */
	set_gate(VECT_APIC_TIMER, intr_apic_timer, GATE_KERNEL);
	set_gate(VECT_SYSCALL, intr_syscall, GATE_USER);	/* int $0x99 */
}

/* idt_load -- point this CPU's IDT register at idt[] (each CPU).        */
void
idt_load(void)
{
	/* lidt takes a 6-byte operand: 16-bit limit, 32-bit base.  packed  */
	/* stops the compiler from inserting 2 padding bytes after limit.   */
	struct {
		unsigned short	limit;
		unsigned long	base;
	} __attribute__((packed)) idtr;

	idtr.limit = sizeof(idt) - 1;
	idtr.base = (unsigned long)idt;
	__asm__ volatile ("lidt %0" : : "m"(idtr));
}

/* === TSS ============================================================== */
/*                                                                        */
/* When an interrupt arrives while a CPU runs ring-3 code, the CPU must   */
/* switch to a ring-0 stack before pushing anything: the user stack       */
/* cannot be trusted.  It takes that stack from the TSS (Task State       */
/* Segment) named by its Task Register:                                   */
/*                                                                        */
/*   SS = tss.ss0, ESP = tss.esp0, then push SS, ESP, EFLAGS, CS, EIP     */
/*                                                                        */
/* The TSS was designed for hardware task switching, which this kernel    */
/* does not use; esp0 and ss0 are the only fields the CPU reads here.     */
/* Each CPU needs its own TSS because each runs a different task with a   */
/* different kernel stack.                                                */

/* Hardware layout (104 bytes).  Only esp0, ss0 and iomap_base matter.   */
struct tss {
	unsigned long	prev_task;
	unsigned long	esp0;		/* ring-0 stack pointer */
	unsigned long	ss0;		/* ring-0 stack segment */
	unsigned long	unused[22];	/* ring 1/2 stacks, saved registers */
	unsigned short	trap;
	unsigned short	iomap_base;	/* offset of the I/O permission map */
};

static struct tss tss[2];		/* one per CPU */

extern unsigned char gdt[];		/* start.s */

/* tss_init -- set up this CPU's TSS and load the Task Register.         */
/* The GDT descriptor (slot 0x28 for CPU 0, 0x30 for CPU 1) is filled     */
/* here because its base is the address of tss[cpu]:                     */
/*                                                                        */
/*   limit[15:0] base[15:0] base[23:16] access flags|limit[19:16] base[31:24] */
/*     103        ------------ &tss[cpu] ------------       0x89   0x00   */
/*                                                                        */
/* access 0x89 = present | DPL 0 | type 9 (available 32-bit TSS).         */
/* flags 0 = limit counted in bytes.                                      */
void
tss_init(int cpu)
{
	unsigned short	sel = SEL_TSS0 + cpu * 8;
	unsigned char	*d = gdt + sel;
	unsigned long	base = (unsigned long)&tss[cpu];
	unsigned long	limit = sizeof(struct tss) - 1;

	tss[cpu].ss0 = SEL_KDATA;
	tss[cpu].esp0 = 0;		/* set per task by tss_set_esp0() */
	/* An I/O map offset at or past the end of the TSS means "no map":  */
	/* ring-3 in/out instructions then always raise #GP.                */
	tss[cpu].iomap_base = sizeof(struct tss);

	d[0] = limit & 0xff;
	d[1] = (limit >> 8) & 0xff;
	d[2] = base & 0xff;
	d[3] = (base >> 8) & 0xff;
	d[4] = (base >> 16) & 0xff;
	d[5] = 0x89;
	d[6] = 0x00;
	d[7] = (base >> 24) & 0xff;

	__asm__ volatile ("ltr %0" : : "r"(sel));
}

/* tss_set_esp0 -- the kernel stack the CPU switches to on the next      */
/* ring 3 -> ring 0 transition.  Must point at the top of the kernel     */
/* stack of the task that is about to run in ring 3.                     */
void
tss_set_esp0(int cpu, unsigned long esp0)
{
	tss[cpu].esp0 = esp0;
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
	sched_tick();		/* count down dly_tsk waits (kernel/sched.c) */

	/* The demo's "Timer tick =" line (kernel/user.c draws the label).  */
	/* Shown from here, like v0.0.1, so it changes on every tick.       */
	video_write_dec_at(2, 16, timer_ticks, 10, 0x07);

	/* Tell the master PIC we are done.  Until it gets EOI it delivers */
	/* no further IRQ of this or lower priority.                       */
	outb(PIC_MASTER_CMD, PIC_EOI);
}

/* c_intr_irq1 -- keyboard (called from intr_irq1 in intr.s).           */
void
c_intr_irq1(void)
{
	key_intr();		/* keyboard.c */
	outb(PIC_MASTER_CMD, PIC_EOI);
}

/* === System call ====================================================== */

/* c_intr_syscall -- int $0x99 (called from intr_syscall in intr.s).     */
/* The function code and arguments are the user's EAX, EBX, ECX, EDX,    */
/* ESI, EDI as saved by SAVE_ALL.  Storing the result in regs->eax makes */
/* RESTORE_ALL load it into the user's EAX: the call's return value.     */
void
c_intr_syscall(struct pt_regs *regs)
{
	regs->eax = syscall_dispatch(regs->eax, regs->ebx, regs->ecx,
				     regs->edx, regs->esi, regs->edi);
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

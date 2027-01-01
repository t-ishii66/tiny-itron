/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* main.c -- C entry point, called from start.s on each CPU              */
/*                                                                        */
/* Step 3 of the v0.1.0 rewrite: boot, VGA, interrupts, and one test      */
/* task that runs in ring 3 and prints through system calls.  Real tasks  */
/* (task control blocks, scheduling) and the second CPU come later.       */

#include "../include/itron.h"
#include "../include/exd.h"
#include "x86.h"
#include "video.h"
#include "interrupt.h"

void start_task(struct pt_regs *frame);	/* intr.s, never returns */

/* === Temporary ring-3 test task ======================================= */
/* Until paging separates user and kernel memory (step 8), ring-3 code    */
/* can still read kernel variables such as timer_ticks directly.          */

static void
test_task(void)
{
	unsigned short	cs;

	/* Reading CS is allowed in ring 3.  Its low 2 bits are the current */
	/* privilege level (CPL): 0 = kernel, 3 = user.                      */
	__asm__ volatile ("movw %%cs, %0" : "=r"(cs));
	print_at(4, 0, "test task running at CPL", 0x07);
	print_dec_at(4, 25, cs & 3, 1, 0x07);

	print_at(5, 0, "seconds since start:", 0x07);
	for (;;)
		print_dec_at(5, 21, timer_ticks / HZ, 6, 0x0e);
}

/* Each stack grows down from the end of its array. */
static unsigned long test_kernel_stack[1024];	/* 4 KB, used by the CPU  */
						/* on interrupts/syscalls */
static unsigned long test_user_stack[1024];	/* 4 KB, used in ring 3   */

/* Build the pt_regs frame that start_task() "returns" through.  It sits */
/* at the top of the task's kernel stack, exactly where the CPU and      */
/* SAVE_ALL would put one if the task were interrupted at test_task:     */
/*                                                                        */
/*   test_kernel_stack                                           end     */
/*   ┌──────────────── ... ───────────┬──────────────────────────┐      */
/*   │        (grows downward)        │ pt_regs: es ds ... ss    │      */
/*   └──────────────── ... ───────────┴──────────────────────────┘      */
/*                                    ^ frame                   ^ esp0   */
static void
start_test_task(void)
{
	unsigned long	kstack_top = (unsigned long)&test_kernel_stack[1024];
	struct pt_regs	*frame = (struct pt_regs *)kstack_top - 1;

	frame->es = SEL_UDATA;
	frame->ds = SEL_UDATA;
	frame->edi = 0;
	frame->esi = 0;
	frame->ebp = 0;
	frame->ebx = 0;
	frame->edx = 0;
	frame->ecx = 0;
	frame->eax = 0;
	frame->eip = (unsigned long)test_task;
	frame->cs = SEL_UCODE;		/* RPL 3: iret drops to ring 3 */
	frame->eflags = 0x202;		/* IF = 1 (bit 9); bit 1 is always 1 */
	frame->esp = (unsigned long)&test_user_stack[1024];
	frame->ss = SEL_UDATA;

	/* Interrupts from ring 3 must land on this task's kernel stack. */
	tss_set_esp0(0, kstack_top);
	start_task(frame);
}

/* === main ============================================================= */

int
main(void)
{
	video_init();
	printk("TinyITRON/386 for PC/AT (SMP)\n");
	printk("Copyright (c) 2000-2026 by t-ishii66. All rights reserved.\n");
	printk("\n");

	idt_init();
	tss_init(0);
	pic_init();
	pit_init();
	irq_unmask(0);			/* PIT */

	/* Interrupts are still off (cli in start.s).  The iret in         */
	/* start_task() loads EFLAGS with IF = 1 as it enters ring 3.      */
	start_test_task();
	return 0;			/* not reached */
}

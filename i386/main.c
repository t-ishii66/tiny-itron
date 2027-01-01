/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* main.c -- C entry points, called from start.s                          */
/*                                                                        */
/*   CPU 0 (BSP)                        CPU 1 (AP)                        */
/*   main()                                                               */
/*     paging, devices, IDT, TSS 0                                        */
/*     kernel_lock()                                                      */
/*     create Task 1, idle Task 5                                         */
/*     smp_start_ap() ───INIT/STARTUP──▶ start.s ──▶ ap_main()            */
/*     run_first_task(0)                   paging, IDT, TSS 1, Local APIC  */
/*       (drops the lock)                  kernel_lock()  (waits for CPU 0)*/
/*                                         create Task 2, idle Task 6      */
/*                                         run_first_task(1)               */
/*                                                                        */
/* A task runs on the CPU that creates it, so each CPU creates its own   */
/* boot-time tasks.                                                       */

#include "../kernel/kernel.h"
#include "video.h"
#include "interrupt.h"
#include "proc.h"
#include "smp.h"
#include "page.h"

/* Demo tasks (kernel/user.c) */
void first_task(VP_INT exinf);
void second_task(VP_INT exinf);
void idle_task(VP_INT exinf);

/* create_task -- create and start a boot-time task on the calling CPU. */
/* The caller holds the kernel lock.                                    */
static void
create_task(ID tskid, void (*task)(VP_INT), PRI pri, VP_INT exinf)
{
	T_CTSK	ctsk;

	ctsk.tskatr = TA_HLNG | TA_ACT;
	ctsk.exinf = exinf;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	sys_cre_tsk(tskid, &ctsk);
}

/* main -- CPU 0. */
int
main(void)
{
	video_init();
	printk("TinyITRON/386 for PC/AT (SMP)\n");
	printk("Copyright (c) 2000-2026 by t-ishii66. All rights reserved.\n");
	printk("\n");

	paging_init();
	paging_enable();
	idt_init();
	idt_load();
	tss_init(0);
	pic_init();
	pit_init();
	irq_unmask(0);			/* PIT */
	irq_unmask(1);			/* keyboard */
	lapic_init();
	apic_timer_init();

	/* The user tasks run at TMAX_TPRI - 1, one above the idle task. */
	/* Task 1 creates Task 3 itself.                                  */
	kernel_lock();
	create_task(1, first_task, TMAX_TPRI - 1, 1);
	create_task(5, idle_task, TMAX_TPRI, 5);

	smp_start_ap();

	/* Interrupts are still off (cli in start.s).  The iret that enters */
	/* the first task loads EFLAGS with IF = 1.                         */
	run_first_task(0);
	return 0;			/* not reached */
}

/* ap_main -- CPU 1.  The IDT, the PIC and the PIT are already set up */
/* by CPU 0; the PIC sends no IRQ to this CPU.                         */
void
ap_main(void)
{
	paging_enable();		/* the tables CPU 0 built */
	idt_load();
	tss_init(1);
	lapic_init();
	apic_timer_init();

	/* Task 2 creates Task 4 itself. */
	kernel_lock();
	create_task(2, second_task, TMAX_TPRI - 1, 2);
	create_task(6, idle_task, TMAX_TPRI, 6);

	run_first_task(1);
}

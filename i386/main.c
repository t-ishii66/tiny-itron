/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* main.c -- C entry point, called from start.s on each CPU              */
/*                                                                        */
/* Step 6 of the v0.1.0 rewrite: CPU 0 only.  main() initialises the      */
/* hardware, creates the tasks that exist from boot, and hands the CPU    */
/* to the scheduler.                                                      */

#include "../kernel/kernel.h"
#include "video.h"
#include "interrupt.h"
#include "proc.h"

/* Demo tasks (kernel/user.c) */
void first_task(VP_INT exinf);
void second_task(VP_INT exinf);
void idle_task(VP_INT exinf);

/* create_task -- create and start a boot-time task on the calling CPU. */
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
	irq_unmask(1);			/* keyboard */

	/* Tasks that exist from boot.  Task 1 creates Task 3 and Task 2   */
	/* creates Task 4.  The user tasks run at TMAX_TPRI - 1, one above */
	/* the idle task.  (Step 7 moves Task 2 to CPU 1.)                 */
	create_task(1, first_task, TMAX_TPRI - 1, 1);
	create_task(2, second_task, TMAX_TPRI - 1, 2);
	create_task(5, idle_task, TMAX_TPRI, 5);

	/* Interrupts are still off (cli in start.s).  The iret that enters */
	/* the first task loads EFLAGS with IF = 1.                         */
	run_first_task(0);
	return 0;			/* not reached */
}

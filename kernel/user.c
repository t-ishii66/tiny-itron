/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* user.c -- the demo tasks (run in ring 3)                               */
/*                                                                        */
/* Step 4 of the v0.1.0 rewrite: Task 1 and Task 3 take turns on CPU 0    */
/* with wup_tsk / slp_tsk.  Semaphores, the keyboard and CPU 1 come in    */
/* later steps.                                                           */
/*                                                                        */
/*   Task 1                          Task 3                               */
/*   cre_tsk(3), act_tsk(3) ───────▶ slp_tsk()  (waits for the first turn)*/
/*   ┌▶ count, show                                                       */
/*   │  wup_tsk(3) ─────────────────▶ (woken)                             */
/*   │  slp_tsk()                     count, show                         */
/*   │  (woken) ◀──────────────────── wup_tsk(1)                          */
/*   └─────                           slp_tsk()                           */

#include "../include/itron.h"
#include "../include/exd.h"

/* Watch these with GDB: print task_count */
UW	task_count[7];		/* per-task loop count, index = task ID */

#define ATTR_GREY	0x07
#define ATTR_GREEN	0x0a
#define ATTR_CYAN	0x0b

#define ROW_TASK1	5
#define ROW_TASK3	7

/* A crude pause so that the counters change at a readable speed.  It */
/* burns CPU in ring 3; timed waits arrive with dly_tsk in step 5.    */
static void
delay(void)
{
	volatile UW	k;

	for (k = 0; k < 20000000; k++)
		;
}

/* == Task 3 (CPU 0) ==================================================== */
void
usr_main(VP_INT exinf)
{
	slp_tsk();			/* wait for the first turn */
	for (;;) {
		task_count[3]++;
		print_dec_at(ROW_TASK3, 19, task_count[3], 8, ATTR_GREEN);
		delay();
		wup_tsk(1);		/* Task 1's turn */
		slp_tsk();		/* until Task 1 gives the turn back */
	}
}

/* == Task 1 (CPU 0), created at boot by main() ========================= */
void
first_task(VP_INT exinf)
{
	T_CTSK	ctsk;

	print_at(ROW_TASK1, 2, "[CPU0]", ATTR_CYAN);
	print_at(ROW_TASK1, 9, "Task1", ATTR_GREEN);
	print_at(ROW_TASK1, 18, "#", ATTR_GREY);
	print_at(ROW_TASK3, 2, "[CPU0]", ATTR_CYAN);
	print_at(ROW_TASK3, 9, "Task3", ATTR_GREEN);
	print_at(ROW_TASK3, 18, "#", ATTR_GREY);

	ctsk.tskatr = TA_HLNG;
	ctsk.exinf = 3;
	ctsk.task = (FP)usr_main;
	ctsk.itskpri = TMAX_TPRI - 1;
	ctsk.stksz = 0;
	ctsk.stk = NULL;		/* the kernel provides the stack */
	cre_tsk(3, &ctsk);		/* runs on CPU 0, like its creator */
	act_tsk(3);

	for (;;) {
		task_count[1]++;
		print_dec_at(ROW_TASK1, 19, task_count[1], 8, ATTR_GREEN);
		delay();
		wup_tsk(3);		/* Task 3's turn */
		slp_tsk();		/* until Task 3 gives the turn back */
	}
}

/* == Idle tasks (Task 5 on CPU 0, Task 6 on CPU 1) ===================== */
/* The lowest priority, and never waits: the scheduler always has a task */
/* to run even when every other task on the CPU is waiting.  hlt would   */
/* be better but is a privileged instruction, so it just spins in ring 3.*/
void
idle_task(VP_INT exinf)
{
	for (;;)
		;
}

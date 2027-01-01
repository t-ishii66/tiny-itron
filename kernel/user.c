/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* user.c -- the demo tasks (run in ring 3)                               */
/*                                                                        */
/* Step 7 of the v0.1.0 rewrite: Tasks 1 and 3 run on CPU 0, Tasks 2 and  */
/* 4 on CPU 1 (a task runs on the CPU of its creator).                    */
/*                                                                        */
/*   Task 1  counts; takes turns with Task 3 (wup_tsk / slp_tsk); shows   */
/*           each line typed on the keyboard (message buffer 1)           */
/*   Task 3  counts; competes with Task 2 for semaphore 1                 */
/*   Task 2  counts; competes with Task 3 for semaphore 1                 */
/*   Task 4  keyboard: characters from the interrupt handler arrive in    */
/*           data queue 2; it echoes them and sends each line to Task 1   */
/*   Task 5  idle                                                         */
/*                                                                        */
/*   key ─IRQ 1─▶ ipsnd_dtq ─▶ [dtq 2] ─▶ Task 4 ─psnd_mbf─▶ [mbf 1] ─▶ Task 1 */

#include "../include/itron.h"
#include "../include/exd.h"

/* Watch these with GDB: print shared_count, print task_count */
UW	shared_count;		/* changed only while holding semaphore 1 */
UW	task_count[7];		/* per-task loop count, index = task ID */

#define SEM_ID		1	/* protects shared_count */
#define KEY_DTQ_ID	2	/* keyboard interrupt -> Task 4 */
#define LINE_MBF_ID	1	/* Task 4 -> Task 1, one typed line per message */

#define ATTR_GREY	0x07
#define ATTR_GREEN	0x0a
#define ATTR_CYAN	0x0b
#define ATTR_RED	0x0c
#define ATTR_MAGENTA	0x0d
#define ATTR_YELLOW	0x0e

#define ROW_TASK1	5
#define ROW_TASK3	7
#define ROW_SHARED	9
#define ROW_TASK2	11
#define ROW_KBD		13

#define COL_COUNT	19	/* 8-digit counter after "#" */
#define COL_SEM		30	/* [LOCK] / [BUSY] */
#define COL_MSG		36	/* Task 1: the last line received */
#define COL_INPUT	20	/* Task 4: the line being typed */

#define LINE_MAX	56	/* typed line: columns 20..75 */
#define PAUSE_TICKS	20	/* 20 / 60 s between counts */

void	usr_main(VP_INT exinf);
void	second_task(VP_INT exinf);
void	kbd_task(VP_INT exinf);

/* new_task -- cre_tsk + act_tsk with a kernel-provided stack.  The new */
/* task runs on the CPU of the task that creates it.                    */
static void
new_task(ID tskid, void (*task)(VP_INT), PRI pri)
{
	T_CTSK	ctsk;

	ctsk.tskatr = TA_HLNG;
	ctsk.exinf = tskid;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	cre_tsk(tskid, &ctsk);
	act_tsk(tskid);
}

/* [CPU0] in cyan, [CPU1] in magenta */
static void
show_label(int row, int cpu, const char *name, UB attr)
{
	if (cpu == 0)
		print_at(row, 2, "[CPU0]", ATTR_CYAN);
	else
		print_at(row, 2, "[CPU1]", ATTR_MAGENTA);
	print_at(row, 9, name, attr);
	print_at(row, 18, "#", ATTR_GREY);
}

static void
show_count(ID tskid, int row, UB attr)
{
	task_count[tskid]++;
	print_dec_at(row, COL_COUNT, task_count[tskid], 8, attr);
}

/* == Semaphore demo, shared by Task 2 and Task 3 ======================= */
/* Each task repeats: stay away for SEM_REST steps, try pol_sem until   */
/* it succeeds, then keep the semaphore for SEM_HOLD steps, adding 1 to */
/* shared_count at each step, and sig_sem.  The other task's pol_sem    */
/* fails ([BUSY]) while it is held.  pol_sem never waits, so the task   */
/* keeps counting either way.                                           */

#define SEM_HOLD	20
#define SEM_REST	40

typedef struct {
	BOOL	have_sem;
	INT	steps;		/* steps spent holding, or resting */
} SEM_USER;

static void
add_shared(UB attr)
{
	shared_count++;
	print_dec_at(ROW_SHARED, COL_COUNT, shared_count, 8, attr);
}

static void
semaphore_step(SEM_USER *u, int row, UB attr)
{
	if (u->have_sem) {
		add_shared(attr);
		u->steps++;
		if (u->steps == SEM_HOLD) {
			sig_sem(SEM_ID);
			u->have_sem = FALSE;
			u->steps = 0;
			fill_at(row, COL_SEM, 6, ' ', ATTR_GREY);
		}
	} else if (u->steps < SEM_REST) {
		u->steps++;
	} else if (pol_sem(SEM_ID) == E_OK) {
		u->have_sem = TRUE;
		u->steps = 0;
		print_at(row, COL_SEM, "[LOCK]", ATTR_YELLOW);
		add_shared(attr);
	} else {
		print_at(row, COL_SEM, "[BUSY]", ATTR_RED);
	}
}

/* == Task 1 (CPU 0), created at boot by main() ========================= */
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;
	T_CMBF	cmbf;
	char	line[LINE_MAX + 1];
	ER_UINT	len;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = 1;		/* binary semaphore: free at first */
	csem.maxsem = 1;
	cre_sem(SEM_ID, &csem);

	cmbf.mbfatr = TA_TFIFO;
	cmbf.maxmsz = LINE_MAX;
	cmbf.mbfsz = 256;		/* room for a few lines */
	cmbf.mbf = NULL;		/* the kernel provides the storage */
	cre_mbf(LINE_MBF_ID, &cmbf);

	show_label(ROW_TASK1, 0, "Task1", ATTR_GREEN);
	show_label(ROW_TASK3, 0, "Task3", ATTR_GREEN);
	print_at(ROW_SHARED, 9, "Shared", ATTR_GREY);
	print_at(ROW_SHARED, 18, "#", ATTR_GREY);
	print_at(ROW_TASK1, COL_MSG - 5, "mbf: -", ATTR_GREY);

	new_task(3, usr_main, TMAX_TPRI - 1);

	for (;;) {
		show_count(1, ROW_TASK1, ATTR_GREEN);

		/* Wait up to PAUSE_TICKS for a typed line.  The timeout also */
		/* paces the loop: no line means E_TMOUT after 20 ticks.      */
		len = trcv_mbf(LINE_MBF_ID, line, PAUSE_TICKS);
		if (len >= 0) {
			line[len] = '\0';
			fill_at(ROW_TASK1, COL_MSG, 80 - COL_MSG, ' ', ATTR_YELLOW);
			print_at(ROW_TASK1, COL_MSG, len > 0 ? line : "-",
				 ATTR_YELLOW);
		}

		wup_tsk(3);		/* Task 3's turn */
		slp_tsk();		/* until Task 3 gives the turn back */
	}
}

/* == Task 3 (CPU 0) ==================================================== */
void
usr_main(VP_INT exinf)
{
	SEM_USER	u = { FALSE, 0 };

	slp_tsk();			/* wait for the first turn */
	for (;;) {
		show_count(3, ROW_TASK3, ATTR_GREEN);
		semaphore_step(&u, ROW_TASK3, ATTR_GREEN);
		dly_tsk(PAUSE_TICKS);
		wup_tsk(1);		/* Task 1's turn */
		slp_tsk();		/* until Task 1 gives the turn back */
	}
}

/* == Task 2 (CPU 1), created at boot by ap_main() ===================== */
void
second_task(VP_INT exinf)
{
	T_CDTQ		cdtq;
	SEM_USER	u = { FALSE, 0 };

	cdtq.dtqatr = TA_TFIFO;
	cdtq.dtqcnt = 16;		/* keys typed faster than Task 4 runs */
	cdtq.dtq = NULL;
	cre_dtq(KEY_DTQ_ID, &cdtq);

	show_label(ROW_TASK2, 1, "Task2", ATTR_MAGENTA);
	show_label(ROW_KBD, 1, "Task4", ATTR_YELLOW);
	print_at(ROW_KBD, 18, ">", ATTR_GREY);

	new_task(4, kbd_task, TMIN_TPRI);	/* highest: reacts at once */

	for (;;) {
		show_count(2, ROW_TASK2, ATTR_MAGENTA);
		semaphore_step(&u, ROW_TASK2, ATTR_MAGENTA);
		dly_tsk(PAUSE_TICKS);
	}
}

/* == Task 4 (CPU 1): keyboard ========================================= */
/* Echo each character; Enter (or a full line) sends the line to Task 1 */
/* through the message buffer and clears the input field.              */
void
kbd_task(VP_INT exinf)
{
	char	line[LINE_MAX];
	INT	len = 0;
	VP_INT	data;
	char	c;
	char	s[2];

	set_key_dtq(KEY_DTQ_ID);	/* ask the keyboard handler for keys */

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);	/* wait for a key */
		c = (char)data;

		if (c == '\b') {
			if (len > 0) {
				len--;
				fill_at(ROW_KBD, COL_INPUT + len, 1, ' ', ATTR_YELLOW);
			}
			continue;
		}
		if (c >= ' ' && c < 0x7f) {
			line[len] = c;
			len++;
			s[0] = c;
			s[1] = '\0';
			print_at(ROW_KBD, COL_INPUT + len - 1, s, ATTR_YELLOW);
		}
		if (c == '\r' || len == LINE_MAX) {
			psnd_mbf(LINE_MBF_ID, line, len);
			fill_at(ROW_KBD, COL_INPUT, LINE_MAX, ' ', ATTR_YELLOW);
			len = 0;
		}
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

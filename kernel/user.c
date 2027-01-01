/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* user.c -- the demo tasks (run in ring 3)                               */
/*                                                                        */
/*   CPU 0  Task 1  counts; takes turns with Task 3 (wup_tsk / slp_tsk)   */
/*          Task 3  counts; shares semaphore 1 with Task 2                */
/*          Task 5  idle                                                  */
/*   CPU 1  Task 2  counts; shares semaphore 1 with Task 3                */
/*          Task 4  keyboard: echoes the keys it receives                 */
/*          Task 6  idle                                                  */
/*                                                                        */
/*   key ─IRQ 1─▶ key_intr (CPU 0) ─ipsnd_dtq─▶ [dtq 1] ─rcv_dtq─▶ Task 4  */
/*                                                                        */
/* Screen:                                                                */
/*                                                                        */
/*    0  TinyITRON/386 SMP (2 CPU)                 [Ctrl+C to quit]       */
/*    2    Timer tick =   nnn     (written by the PIT handler, CPU 0)     */
/*    4  CPU 0  Task 1  #    nnn                                          */
/*    5         Task 3  #    nnn   sem 1: LOCK                            */
/*    7  CPU 1  Task 2  #    nnn   sem 1: wait                            */
/*    8         Task 4  > typed text_                                     */
/*   10  shared_count        nnn                                          */

#include "../include/itron.h"
#include "../include/exd.h"

/* Watch these with GDB: print shared_count, print task_count */
UW	shared_count;		/* changed only while holding semaphore 1 */
UW	task_count[7];		/* per-task loop (Task 4: key) count, index = ID */

#define SEM_ID		1	/* Task 2 and Task 3 take turns holding it */
#define KEY_DTQ_ID	1	/* keyboard interrupt -> Task 4 */

/* VGA attributes (black background) */
#define ATTR_GREY	0x07
#define ATTR_CYAN	0x0b	/* CPU 0 */
#define ATTR_RED	0x0c
#define ATTR_MAGENTA	0x0d	/* CPU 1 */
#define ATTR_YELLOW	0x0e
#define ATTR_WHITE	0x0f

#define ROW_TASK1	4
#define ROW_TASK3	5
#define ROW_TASK2	7
#define ROW_TASK4	8
#define ROW_SHARED	10

#define COL_COUNT	19	/* 8-digit loop counter */
#define COL_SEM		30	/* "sem 1: LOCK" / "sem 1: wait" */
#define COL_INPUT	19	/* Task 4: the text being typed */
#define INPUT_MAX	59	/* columns 19..77; the marker may reach 78 */

/* Task 2 and Task 3 each pause STEP_PAUSE ticks (1/60 s) per loop:   */
/* about 10 loops a second, slow enough to watch.                      */
#define STEP_PAUSE	6

void	usr_main(VP_INT exinf);
void	kbd_task(VP_INT exinf);

/* new_task -- create and start task tskid on the CPU of the caller. */
static void
new_task(ID tskid, void (*task)(VP_INT), PRI pri)
{
	T_CTSK	ctsk;

	ctsk.tskatr = TA_HLNG | TA_ACT;
	ctsk.exinf = tskid;
	ctsk.task = (FP)task;
	ctsk.itskpri = pri;
	ctsk.stksz = 0;
	ctsk.stk = NULL;
	cre_tsk(tskid, &ctsk);
}

/* show_count -- one more loop of task tskid: show its counter. */
static void
show_count(ID tskid, int row, UB attr)
{
	task_count[tskid]++;
	print_dec_at(row, COL_COUNT, task_count[tskid], 8, attr);
}

/* draw_screen -- the fixed part of the screen (Task 1, at start).  */
/* The kernel cleared the screen at boot (video_init).              */
static void
draw_screen(void)
{
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	print_at(2, 4, "Timer tick =", ATTR_GREY);

	print_at(ROW_TASK1, 2, "CPU 0", ATTR_CYAN);
	print_at(ROW_TASK1, 9, "Task 1  #", ATTR_CYAN);
	print_at(ROW_TASK3, 9, "Task 3  #", ATTR_CYAN);
	print_at(ROW_TASK2, 2, "CPU 1", ATTR_MAGENTA);
	print_at(ROW_TASK2, 9, "Task 2  #", ATTR_MAGENTA);
	print_at(ROW_TASK4, 9, "Task 4  >", ATTR_MAGENTA);
	print_at(ROW_TASK4, COL_INPUT, "_", ATTR_YELLOW);
	print_at(ROW_SHARED, 2, "shared_count", ATTR_GREY);

	print_at(24, 2, "Copyright (c) 2000-2026 t-ishii66. All rights reserved.",
		 ATTR_GREY);
}

/* == Semaphore demo, shared by Task 2 and Task 3 ======================= */
/* Each task repeats: rest SEM_REST loops, take the semaphore with      */
/* wai_sem, hold it SEM_HOLD loops adding 1 to shared_count each loop,  */
/* then give it back with sig_sem.  Holding is longer than resting, so  */
/* the task that wants the semaphore usually finds it taken and waits:  */
/* its wai_sem blocks until the other CPU's task calls sig_sem.         */

#define SEM_REST	10
#define SEM_HOLD	20

typedef struct {
	int	row;		/* the task's screen row */
	UB	attr;		/* the task's color */
	BOOL	have_sem;
	INT	loops;		/* loops spent resting, or holding */
} SEM_USER;

static void
semaphore_step(SEM_USER *u)
{
	u->loops++;
	if (!u->have_sem) {
		if (u->loops < SEM_REST)
			return;
		print_at(u->row, COL_SEM, "sem 1: wait", ATTR_RED);
		wai_sem(SEM_ID);	/* may block until the other's sig_sem */
		print_at(u->row, COL_SEM, "sem 1: LOCK", ATTR_YELLOW);
		u->have_sem = TRUE;
		u->loops = 0;
	} else {
		shared_count++;
		print_dec_at(ROW_SHARED, COL_COUNT, shared_count, 8, u->attr);
		if (u->loops < SEM_HOLD)
			return;
		sig_sem(SEM_ID);	/* wakes the other task if it waits */
		print_at(u->row, COL_SEM, "           ", ATTR_GREY);
		u->have_sem = FALSE;
		u->loops = 0;
	}
}

/* == Task 1 (CPU 0), created at boot by main() ========================= */
/* Task 1 and Task 3 take turns: each wakes the other and goes to sleep. */
/* While Task 3 waits for the semaphore, Task 1 sleeps too, and CPU 0    */
/* runs only its idle task.                                              */
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = 1;		/* binary semaphore: free at first */
	csem.maxsem = 1;
	cre_sem(SEM_ID, &csem);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();

	for (;;) {
		show_count(1, ROW_TASK1, ATTR_CYAN);
		wup_tsk(3);		/* Task 3's turn */
		slp_tsk();		/* until Task 3 gives the turn back */
	}
}

/* == Task 3 (CPU 0) ==================================================== */
void
usr_main(VP_INT exinf)
{
	SEM_USER	u = { ROW_TASK3, ATTR_CYAN, FALSE, 0 };

	slp_tsk();			/* wait for the first turn */
	for (;;) {
		show_count(3, ROW_TASK3, ATTR_CYAN);
		semaphore_step(&u);
		dly_tsk(STEP_PAUSE);
		wup_tsk(1);		/* Task 1's turn */
		slp_tsk();		/* until Task 1 gives the turn back */
	}
}

/* == Task 2 (CPU 1), created at boot by ap_main() ===================== */
void
second_task(VP_INT exinf)
{
	T_CDTQ		cdtq;
	SEM_USER	u = { ROW_TASK2, ATTR_MAGENTA, FALSE, 0 };

	cdtq.dtqatr = TA_TFIFO;
	cdtq.dtqcnt = 16;		/* keys typed faster than Task 4 runs */
	cdtq.dtq = NULL;
	cre_dtq(KEY_DTQ_ID, &cdtq);

	new_task(4, kbd_task, TMIN_TPRI);	/* highest: reacts at once */

	for (;;) {
		show_count(2, ROW_TASK2, ATTR_MAGENTA);
		semaphore_step(&u);
		dly_tsk(STEP_PAUSE);
	}
}

/* == Task 4 (CPU 1): keyboard ========================================= */
/* Echo each character after "Task 4 >"; '_' marks where the next one  */
/* goes.  Enter clears the line.  The key is read on CPU 0 (IRQ 1 goes */
/* only there) and arrives here, on CPU 1, through the data queue.     */
void
kbd_task(VP_INT exinf)
{
	INT	len = 0;		/* characters on the line */
	VP_INT	data;
	char	s[2];

	set_key_dtq(KEY_DTQ_ID);	/* ask the keyboard handler for keys */

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);	/* wait for a key */
		task_count[4]++;

		if ((char)data == '\r' || len == INPUT_MAX) {
			for (; len > 0; len--)	/* erase the line */
				print_at(ROW_TASK4, COL_INPUT + len, " ", ATTR_YELLOW);
		} else if ((char)data == '\b') {
			if (len > 0)
				len--;
		} else {
			s[0] = (char)data;
			s[1] = '\0';
			print_at(ROW_TASK4, COL_INPUT + len, s, ATTR_YELLOW);
			len++;
		}
		/* the marker, and a blank over the old one after a Backspace */
		print_at(ROW_TASK4, COL_INPUT + len, "_ ", ATTR_YELLOW);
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

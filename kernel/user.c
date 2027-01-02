/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* user.c -- the demo tasks (run in ring 3)                               */
/*                                                                        */
/* A bucket relay: each typed character is passed from task to task,     */
/* slowly enough to watch, and crosses from CPU 1 to CPU 0 on the way.   */
/*                                                                        */
/*   key ─IRQ 1─▶ key_intr (CPU 0) ─ipsnd_dtq─▶ [dtq 1]                   */
/*       ─▶ Task 4 (CPU 1) ─psnd_dtq─▶ [dtq 2]                            */
/*       ─▶ Task 2 (CPU 1) ─psnd_dtq─▶ [dtq 3]     CPU 1 → CPU 0          */
/*       ─▶ Task 3 (CPU 0) ─psnd_dtq─▶ [dtq 4]                            */
/*       ─▶ Task 1 (CPU 0)  shows it last and gives the bucket back       */
/*                                                                        */
/* Semaphore 1 counts the buckets (NUM_BUCKETS).  Task 4 takes one with  */
/* wai_sem before it passes a character on; Task 1 returns it with       */
/* sig_sem after showing the character.  So at most NUM_BUCKETS          */
/* characters are on the way at once; when all buckets are out, Task 4   */
/* waits, and the keys typed meanwhile wait in dtq 1.                    */
/*                                                                        */
/* Screen:                                                                */
/*                                                                        */
/*    0  TinyITRON/386 SMP (2 CPU)                 [Ctrl+C to quit]       */
/*    2    Timer tick =   nnn     (written by the PIT handler, CPU 0)     */
/*    4  sem 1   bucket ■ ■ ■                                             */
/*    6  CPU 1  Task 4  > hello_                    sem 1: wait           */
/*    8  CPU 1  Task 2    hell                                            */
/*   10  CPU 0  Task 3    he                                              */
/*   12  CPU 0  Task 1    h                                               */

#include "../include/itron.h"
#include "../include/exd.h"

/* Watch these with GDB: print task_count, print chars_sent - chars_shown */
UW	task_count[7];		/* characters each task handled, index = ID */
UW	chars_sent;		/* by Task 4: buckets taken */
UW	chars_shown;		/* by Task 1: buckets given back */

#define SEM_BUCKET	1
#define KEY_DTQ_ID	1	/* keyboard interrupt -> Task 4 */
				/* dtq 2, 3, 4: into Task 2, 3, 1 */

/* Three buckets, one for each runner that holds a character (Task 2, */
/* 3 and 1): all three can be busy at once, and a fourth bucket would */
/* only wait in a queue.  Typing faster than the relay runs out of    */
/* buckets, and Task 4 has to wait.                                   */
#define NUM_BUCKETS	3

/* Each relay task holds a character STEP_PAUSE ticks (1/60 s) before  */
/* it passes it on: 0.2 s a step, slow enough to follow with the eye.  */
#define STEP_PAUSE	12

/* VGA attributes (black background) */
#define ATTR_DARK	0x08
#define ATTR_GREY	0x07
#define ATTR_CYAN	0x0b	/* CPU 0 */
#define ATTR_RED	0x0c
#define ATTR_MAGENTA	0x0d	/* CPU 1 */
#define ATTR_YELLOW	0x0e
#define ATTR_WHITE	0x0f

#define ROW_BUCKET	4
#define ROW_TASK4	6
#define ROW_TASK2	8
#define ROW_TASK3	10
#define ROW_TASK1	12

#define COL_TEXT	19	/* where each task's text starts */
#define LINE_MAX	40	/* characters on a line */
#define COL_STATUS	62	/* Task 4: "sem 1: wait" */

/* Code page 437 characters of the VGA font */
#define CH_BOX		"\xfe"	/* ■ */
#define CH_DOWN		"\x19"	/* ↓ */
#define CH_RIGHT	"\x1a"	/* → */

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

/* new_dtq -- create data queue dtqid holding up to dtqcnt characters. */
static void
new_dtq(ID dtqid, UINT dtqcnt)
{
	T_CDTQ	cdtq;

	cdtq.dtqatr = TA_TFIFO;
	cdtq.dtqcnt = dtqcnt;
	cdtq.dtq = NULL;
	cre_dtq(dtqid, &cdtq);
}

/* draw_screen -- the fixed part of the screen (Task 1, at start).  */
/* The kernel cleared the screen at boot (video_init).              */
static void
draw_screen(void)
{
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	print_at(2, 4, "Timer tick =", ATTR_GREY);

	print_at(ROW_BUCKET, 2, "sem 1", ATTR_GREY);
	print_at(ROW_BUCKET, 10, "bucket", ATTR_GREY);

	print_at(ROW_TASK4, 2, "CPU 1  Task 4  >", ATTR_MAGENTA);
	print_at(ROW_TASK4, COL_TEXT, "_", ATTR_YELLOW);
	print_at(ROW_TASK4 + 1, COL_TEXT, CH_DOWN " dtq 2", ATTR_DARK);
	print_at(ROW_TASK2, 2, "CPU 1  Task 2", ATTR_MAGENTA);
	print_at(ROW_TASK2 + 1, COL_TEXT, CH_DOWN " dtq 3", ATTR_DARK);
	print_at(ROW_TASK2 + 1, 30, "CPU 1 " CH_RIGHT " CPU 0", ATTR_GREY);
	print_at(ROW_TASK3, 2, "CPU 0  Task 3", ATTR_CYAN);
	print_at(ROW_TASK3 + 1, COL_TEXT, CH_DOWN " dtq 4", ATTR_DARK);
	print_at(ROW_TASK1, 2, "CPU 0  Task 1", ATTR_CYAN);

	print_at(24, 2, "Copyright (c) 2000-2027 t-ishii66. All rights reserved.",
		 ATTR_GREY);
}

/* draw_buckets -- one box per bucket; lit while it carries a character. */
static void
draw_buckets(void)
{
	UW	out = chars_sent - chars_shown;	/* buckets on the way */
	INT	i;

	for (i = 0; i < NUM_BUCKETS; i++)
		print_at(ROW_BUCKET, 17 + 2 * i, CH_BOX,
			 i < out ? ATTR_YELLOW : ATTR_DARK);
}

/* show_char -- add character c to a task's line; Enter ('\r') clears it. */
static void
show_char(int row, INT *len, char c, UB attr)
{
	char	s[2];

	if (c == '\r') {
		for (; *len > 0; (*len)--)
			print_at(row, COL_TEXT + *len - 1, " ", attr);
		return;
	}
	s[0] = c;
	s[1] = '\0';
	print_at(row, COL_TEXT + *len, s, attr);
	(*len)++;
}

/* relay -- the body of Task 2, 3 and 1: take a character from data   */
/* queue in, hold it a moment, show it, and pass it to data queue out. */
/* The last task (out = 0) gives the bucket back instead.              */
static void
relay(ID tskid, ID in, ID out, int row, UB attr)
{
	INT	len = 0;
	VP_INT	data;

	for (;;) {
		rcv_dtq(in, &data);	/* wait for the next character */
		dly_tsk(STEP_PAUSE);	/* carrying it takes a while */
		task_count[tskid]++;
		show_char(row, &len, (char)data, attr);

		if (out != 0) {
			psnd_dtq(out, data);
		} else {
			chars_shown++;
			draw_buckets();
			sig_sem(SEM_BUCKET);	/* may wake Task 4 on CPU 1 */
		}
	}
}

/* == Task 1 (CPU 0), created at boot by main() ========================= */
/* Creates the semaphore, the relay's data queues and Task 3, then     */
/* is the last runner of the relay.                                    */
void
first_task(VP_INT exinf)
{
	T_CSEM	csem;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = NUM_BUCKETS;	/* all buckets free at first */
	csem.maxsem = NUM_BUCKETS;
	cre_sem(SEM_BUCKET, &csem);

	/* A queue never holds more than the buckets on the way. */
	new_dtq(2, NUM_BUCKETS);
	new_dtq(3, NUM_BUCKETS);
	new_dtq(4, NUM_BUCKETS);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();
	draw_buckets();

	relay(1, 4, 0, ROW_TASK1, ATTR_CYAN);
}

/* == Task 3 (CPU 0) ==================================================== */
void
usr_main(VP_INT exinf)
{
	relay(3, 3, 4, ROW_TASK3, ATTR_CYAN);
}

/* == Task 2 (CPU 1), created at boot by ap_main() ===================== */
/* Creates the keyboard queue and Task 4.  Task 1 creates dtq 2 and 3  */
/* at boot, long before the first key can reach this task.             */
void
second_task(VP_INT exinf)
{
	new_dtq(KEY_DTQ_ID, 16);	/* keys typed while Task 4 waits */
	new_task(4, kbd_task, TMIN_TPRI);	/* highest: reacts at once */

	relay(2, 2, 3, ROW_TASK2, ATTR_MAGENTA);
}

/* == Task 4 (CPU 1): keyboard, the first runner ======================= */
/* Echo each key after "Task 4 >" ('_' marks where the next one goes), */
/* take a bucket and start the character down the relay.  The key is   */
/* read on CPU 0 (IRQ 1 goes only there) and arrives through dtq 1.    */
/* A sent character cannot be taken back, so Backspace is ignored.     */
void
kbd_task(VP_INT exinf)
{
	INT	len = 0;		/* characters on the line */
	VP_INT	data;
	char	c;

	set_key_dtq(KEY_DTQ_ID);	/* ask the keyboard handler for keys */

	for (;;) {
		rcv_dtq(KEY_DTQ_ID, &data);	/* wait for a key */
		c = (char)data;
		if (c == '\b' || (c != '\r' && len == LINE_MAX))
			continue;
		task_count[4]++;
		print_at(ROW_TASK4, COL_TEXT + len, " ", ATTR_YELLOW);
		show_char(ROW_TASK4, &len, c, ATTR_YELLOW);
		print_at(ROW_TASK4, COL_TEXT + len, "_", ATTR_YELLOW);

		print_at(ROW_TASK4, COL_STATUS, "sem 1: wait", ATTR_RED);
		wai_sem(SEM_BUCKET);	/* blocks while all buckets are out */
		print_at(ROW_TASK4, COL_STATUS, "           ", ATTR_GREY);
		chars_sent++;
		draw_buckets();
		psnd_dtq(2, data);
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

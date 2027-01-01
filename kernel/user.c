/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* user.c -- the demo tasks (run in ring 3)                               */
/*                                                                        */
/*   CPU 0  Task 1  counts; takes turns with Task 3 (wup_tsk / slp_tsk);  */
/*                  shows each line typed on the keyboard (mbf 1)         */
/*          Task 3  counts; competes with Task 2 for semaphore 1          */
/*          Task 5  idle                                                  */
/*   CPU 1  Task 2  counts; competes with Task 3 for semaphore 1          */
/*          Task 4  keyboard: echoes keys, sends each line to Task 1      */
/*          Task 6  idle                                                  */
/*                                                                        */
/*   key ─IRQ 1─▶ ipsnd_dtq ─▶ [dtq 2] ─▶ Task 4 ─psnd_mbf─▶ [mbf 1] ─▶ Task 1 */
/*                                                                        */
/* Screen (rows):                                                         */
/*    0  title                     3  timer tick (i386/interrupt.c)       */
/*    5  Task 1 + last line        7  Task 3 + [LOCK]---+ / [BUSY]---+    */
/*    8  '\' while Task 3 holds    9  +---> Shared (sem 1)  shared_count  */
/*   10  '/' while Task 2 holds   11  Task 2 + [LOCK]---+ / [BUSY]---+    */
/*   13  Task 4 input line     16-22  diagram                             */
/*   24  copyright                                                        */

#include "../include/itron.h"
#include "../include/exd.h"

/* Watch these with GDB: print shared_count, print task_count */
UW	shared_count;		/* changed only while holding semaphore 1 */
UW	task_count[7];		/* per-task loop (Task 4: key) count, index = ID */

#define SEM_ID		1	/* protects shared_count */
#define KEY_DTQ_ID	2	/* keyboard interrupt -> Task 4 */
#define LINE_MBF_ID	1	/* Task 4 -> Task 1, one typed line per message */

/* VGA attributes (black background) */
#define ATTR_DARK	0x08
#define ATTR_GREY	0x07
#define ATTR_GREEN	0x0a
#define ATTR_CYAN	0x0b
#define ATTR_RED	0x0c
#define ATTR_MAGENTA	0x0d
#define ATTR_YELLOW	0x0e
#define ATTR_WHITE	0x0f

#define ROW_TASK1	5
#define ROW_TASK3	7
#define ROW_ARROW_UP	8
#define ROW_SHARED	9
#define ROW_ARROW_DN	10
#define ROW_TASK2	11
#define ROW_KBD		13

#define COL_SPIN	15	/* | / - \ turns once per loop */
#define COL_COUNT	19	/* 8-digit counter after "#" */
#define COL_SEM		30	/* [LOCK]---+ / [BUSY]---+ */
#define COL_DIAG	40	/* the '\' or '/' below / above the '+' */
#define COL_SHARED	41	/* +---> Shared (sem 1) */
#define COL_SHARED_N	67	/* shared_count */
#define COL_MSG		36	/* Task 1: the last line received */
#define COL_INPUT	20	/* Task 4: the line being typed */

#define LINE_MAX	56	/* typed line: columns 20..75 */

/* Pacing, in ticks (1/60 s).  Task 1 waits up to MBF_WAIT for a line */
/* each time round; Task 2 and Task 3 pause STEP_PAUSE per count.     */
/* About the speeds v0.0.1's busy loops gave on QEMU.                 */
#define MBF_WAIT	20
#define STEP_PAUSE	6

static const char	spin_chars[4] = { '|', '/', '-', '\\' };

void	usr_main(VP_INT exinf);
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

/* count_up -- one more loop of task tskid: turn its spinner. */
static void
count_up(ID tskid, int row, UB attr)
{
	char	s[2];

	task_count[tskid]++;
	s[0] = spin_chars[task_count[tskid] % 4];
	s[1] = '\0';
	print_at(row, COL_SPIN, s, attr);
}

/* show_count -- count_up and show the counter.  (8 digits last over */
/* 100 days even at Task 2's ~10 counts a second.)                   */
static void
show_count(ID tskid, int row, UB attr)
{
	count_up(tskid, row, attr);
	print_dec_at(row, COL_COUNT, task_count[tskid], 8, attr);
}

/* draw_screen -- the fixed part of the screen (Task 1, at start). */
static void
draw_screen(void)
{
	clear_screen();
	print_at(0, 2, "TinyITRON/386 SMP (2 CPU)", ATTR_WHITE);
	print_at(0, 56, "[Ctrl+C to quit]", ATTR_GREY);
	fill_at(1, 2, 76, '=', ATTR_GREY);
	print_at(3, 4, "Timer", ATTR_CYAN);
	print_at(3, 14, "tick =", ATTR_GREY);

	print_at(ROW_TASK1, 2, "[CPU0]", ATTR_CYAN);
	print_at(ROW_TASK1, 9, "Task1", ATTR_GREEN);
	print_at(ROW_TASK1, 18, "#", ATTR_GREY);
	print_at(ROW_TASK1, 31, "mbf:", ATTR_DARK);
	print_at(ROW_TASK1, COL_MSG, "-", ATTR_DARK);

	print_at(ROW_TASK3, 2, "[CPU0]", ATTR_CYAN);
	print_at(ROW_TASK3, 9, "Task3", ATTR_GREEN);
	print_at(ROW_TASK3, 18, "#", ATTR_GREY);

	print_at(ROW_SHARED, COL_SHARED, "+---> Shared (sem 1)", ATTR_DARK);
	print_at(ROW_SHARED, 65, "#", ATTR_GREY);

	print_at(ROW_TASK2, 2, "[CPU1]", ATTR_MAGENTA);
	print_at(ROW_TASK2, 9, "Task2", ATTR_MAGENTA);
	print_at(ROW_TASK2, 18, "#", ATTR_GREY);

	print_at(ROW_KBD, 2, "[CPU1]", ATTR_MAGENTA);
	print_at(ROW_KBD, 9, "Task4", ATTR_YELLOW);
	print_at(ROW_KBD, 18, ">", ATTR_GREY);
	/* The cursor takes the color of the cell under it: yellow. */
	fill_at(ROW_KBD, COL_INPUT, LINE_MAX, ' ', ATTR_YELLOW);
	set_cursor(ROW_KBD, COL_INPUT);

	print_at(16, 22, ".---------.", ATTR_CYAN);
	print_at(17, 22, "|  CPU 0  |", ATTR_CYAN);
	print_at(18, 22, "| Task1,3 |", ATTR_CYAN);
	print_at(19, 22, "|  Idle5  |", ATTR_CYAN);
	print_at(20, 22, "'---------'", ATTR_CYAN);
	print_at(16, 46, ".---------.", ATTR_MAGENTA);
	print_at(17, 46, "|  CPU 1  |", ATTR_MAGENTA);
	print_at(18, 46, "| Task2,4 |", ATTR_MAGENTA);
	print_at(19, 46, "|  Idle6  |", ATTR_MAGENTA);
	print_at(20, 46, "'---------'", ATTR_MAGENTA);
	print_at(18, 33, "---[ BKL ]---", ATTR_YELLOW);
	print_at(21, 28, "\\", ATTR_DARK);
	print_at(21, 50, "/", ATTR_DARK);
	print_at(22, 29, "'---", ATTR_DARK);
	print_at(22, 33, " Shared Memory ", ATTR_WHITE);
	print_at(22, 48, "---'", ATTR_DARK);

	print_at(24, 2, "Copyright (c) 2000-2026 t-ishii66. All rights reserved.",
		 ATTR_DARK);
}

/* == Semaphore demo, shared by Task 2 and Task 3 ======================= */
/* Each task repeats: stay away for SEM_REST steps, try pol_sem until   */
/* it succeeds, then keep the semaphore for SEM_HOLD steps, adding 1 to */
/* shared_count at each step, and sig_sem.  The other task's pol_sem    */
/* fails ([BUSY]) while it is held.  pol_sem never waits, so the task   */
/* keeps counting either way.                                           */
/*                                                                      */
/* While a task holds the semaphore an arrow joins its row to Shared:   */
/*                                                                      */
/*   [CPU0] Task3 ... [LOCK]---+                                        */
/*                              \                                       */
/*                               +---> Shared (sem 1)    #  nnn         */

#define SEM_HOLD	20
#define SEM_REST	40

typedef struct {
	int	row;		/* the task's screen row */
	int	arrow_row;	/* row of its '\' or '/' */
	char	arrow;
	UB	attr;		/* the task's color */
	BOOL	have_sem;
	INT	steps;		/* steps spent holding, or resting */
} SEM_USER;

static void
add_shared(SEM_USER *u)
{
	shared_count++;
	print_dec_at(ROW_SHARED, COL_SHARED_N, shared_count, 8, u->attr);
}

static void
semaphore_step(SEM_USER *u)
{
	if (u->have_sem) {
		add_shared(u);
		u->steps++;
		if (u->steps == SEM_HOLD) {
			sig_sem(SEM_ID);
			u->have_sem = FALSE;
			u->steps = 0;
			fill_at(u->row, COL_SEM, 10, ' ', ATTR_DARK);
			fill_at(u->arrow_row, COL_DIAG, 1, ' ', ATTR_DARK);
			print_at(ROW_SHARED, COL_SHARED, "+---> Shared (sem 1)",
				 ATTR_DARK);
		}
	} else if (u->steps < SEM_REST) {
		u->steps++;
	} else if (pol_sem(SEM_ID) == E_OK) {
		u->have_sem = TRUE;
		u->steps = 0;
		print_at(u->row, COL_SEM, "[LOCK]---+", ATTR_YELLOW);
		fill_at(u->arrow_row, COL_DIAG, 1, u->arrow, u->attr);
		print_at(ROW_SHARED, COL_SHARED, "+---> Shared (sem 1)", u->attr);
		add_shared(u);
	} else {
		print_at(u->row, COL_SEM, "[BUSY]---+", ATTR_RED);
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
	int	n;

	csem.sematr = TA_TFIFO;
	csem.isemcnt = 1;		/* binary semaphore: free at first */
	csem.maxsem = 1;
	cre_sem(SEM_ID, &csem);

	cmbf.mbfatr = TA_TFIFO;
	cmbf.maxmsz = LINE_MAX;
	cmbf.mbfsz = 256;		/* room for a few lines */
	cmbf.mbf = NULL;		/* the kernel provides the storage */
	cre_mbf(LINE_MBF_ID, &cmbf);

	new_task(3, usr_main, TMAX_TPRI - 1);
	draw_screen();

	for (;;) {
		show_count(1, ROW_TASK1, ATTR_GREEN);

		/* Wait up to MBF_WAIT ticks for a typed line.  The timeout */
		/* also paces the loop: no line means E_TMOUT.              */
		len = trcv_mbf(LINE_MBF_ID, line, MBF_WAIT);
		if (len > 0) {
			n = len;
			if (n > 80 - COL_MSG)	/* cut at the right edge */
				n = 80 - COL_MSG;
			line[n] = '\0';
			fill_at(ROW_TASK1, COL_MSG, 80 - COL_MSG, ' ', ATTR_YELLOW);
			print_at(ROW_TASK1, COL_MSG, line, ATTR_YELLOW);
		} else if (len == 0) {		/* empty line: back to "-" */
			fill_at(ROW_TASK1, COL_MSG, 80 - COL_MSG, ' ', ATTR_DARK);
			print_at(ROW_TASK1, COL_MSG, "-", ATTR_DARK);
		}

		wup_tsk(3);		/* Task 3's turn */
		slp_tsk();		/* until Task 3 gives the turn back */
	}
}

/* == Task 3 (CPU 0) ==================================================== */
void
usr_main(VP_INT exinf)
{
	SEM_USER	u = { ROW_TASK3, ROW_ARROW_UP, '\\', ATTR_GREEN, FALSE, 0 };

	slp_tsk();			/* wait for the first turn */
	for (;;) {
		show_count(3, ROW_TASK3, ATTR_GREEN);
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
	SEM_USER	u = { ROW_TASK2, ROW_ARROW_DN, '/', ATTR_MAGENTA, FALSE, 0 };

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
/* Echo each character; Enter (or a full line) sends the line to Task 1 */
/* through the message buffer and clears the input field.  The spinner */
/* turns once per key, showing that Task 4 woke up.                    */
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
		count_up(4, ROW_KBD, ATTR_YELLOW);

		if (c == '\b') {
			if (len > 0)
				len--;
			fill_at(ROW_KBD, COL_INPUT + len, 1, ' ', ATTR_YELLOW);
		} else if (c >= ' ' && c < 0x7f) {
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
		set_cursor(ROW_KBD, COL_INPUT + len);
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

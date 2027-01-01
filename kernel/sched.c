/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sched.c -- task states and the scheduler                               */
/*                                                                        */
/* There are no linked lists here.  The "ready queue" and the wait queues */
/* are simply the tasks in tsk[] whose tskstat / tskwait say so, and the   */
/* order inside a queue is kept in tsk[].order: every time a task joins a  */
/* queue it gets the next value of order_counter, so a smaller order means */
/* "joined earlier".  With at most 16 tasks, scanning the whole table is   */
/* cheap and much easier to follow than list manipulation.  (Production    */
/* RTOSes use per-priority lists so that selection is O(1).)               */
/*                                                                        */
/*              make_ready()             schedule()                        */
/*   TTS_DMT ────────────────▶ TTS_RDY ─────────────▶ TTS_RUN              */
/*                               ▲  ◀──────────────────  │                 */
/*                               │   schedule() picks    │ make_wait()     */
/*              release_wait()   │   someone else        ▼                 */
/*              (or make_ready)  └──────────────────── TTS_WAI             */
/*                                                                        */
/* Timeouts work the same way: there is no timeout queue, only            */
/* tsk[].lefttmo, which sched_tick() counts down once per PIT tick.       */

#include "kernel.h"

T_TSK	tsk[MAX_TSKID + 1];
ID	run_tskid[NUM_CPUS];

/* switch_request[cpu] = 1: "task states changed, run schedule() on this  */
/* CPU at the next exit from the kernel".  Checked by switch_task()       */
/* (i386/proc.c) on the way out of every interrupt and system call.       */
int	switch_request[NUM_CPUS];

/* Source of tsk[].order.  It would wrap after 2^32 queue entries; this    */
/* kernel ignores that.                                                   */
static UINT	order_counter;

/* A state change on one CPU can matter to the other one too (a task     */
/* made ready there, or a higher-priority task woken), so ask both.      */
static void
request_switch(void)
{
	int	cpu;

	for (cpu = 0; cpu < NUM_CPUS; cpu++)
		switch_request[cpu] = 1;
}

/* make_ready -- put a task at the tail of the ready queue of its priority. */
void
make_ready(ID tskid)
{
	order_counter++;
	tsk[tskid].tskstat = TTS_RDY;
	tsk[tskid].tskwait = 0;
	tsk[tskid].order = order_counter;
	request_switch();
}

/* make_wait -- the task stops running until release_wait() (or, for a  */
/* timed wait, until tmout ticks have passed).  It is placed at the tail */
/* of the wait queue it joins; tskwait and wobjid say which one (e.g.    */
/* TTW_SEM and semaphore 1).                                             */
/* tmout: a number of ticks (> 0), or TMO_FEVR to wait without limit.    */
void
make_wait(ID tskid, UINT tskwait, ID wobjid, TMO tmout)
{
	order_counter++;
	tsk[tskid].tskstat = TTS_WAI;
	tsk[tskid].tskwait = tskwait;
	tsk[tskid].wobjid = wobjid;
	tsk[tskid].lefttmo = tmout;
	tsk[tskid].order = order_counter;
	request_switch();
}

/* release_wait -- end a task's wait.  ercd becomes the return value of  */
/* the service call it was waiting in: proc_set_return() overwrites EAX */
/* in its saved frame, which RESTORE_ALL loads when it runs again.       */
void
release_wait(ID tskid, ER ercd)
{
	proc_set_return(tskid, ercd);
	make_ready(tskid);
}

/* first_waiter -- the head of a wait queue: of the tasks waiting for   */
/* (tskwait, wobjid), the one that started waiting first.  0 if none.   */
/* All objects in this kernel serve waiting tasks in FIFO order        */
/* (TA_TFIFO); TA_TPRI would compare tskpri first, as schedule() does.  */
ID
first_waiter(UINT tskwait, ID wobjid)
{
	ID	best = 0;
	ID	id;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].tskstat != TTS_WAI || tsk[id].tskwait != tskwait
		    || tsk[id].wobjid != wobjid)
			continue;
		if (best == 0 || tsk[id].order < tsk[best].order)
			best = id;
	}
	return best;
}

/* sched_tick -- called by the PIT interrupt (HZ times a second).        */
/* Every timed wait loses one tick; a wait that reaches 0 ends.  For     */
/* dly_tsk reaching the time is the normal end (E_OK); for any other    */
/* wait it means the awaited event never came (E_TMOUT).                */
void
sched_tick(void)
{
	ID	id;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].tskstat != TTS_WAI || tsk[id].lefttmo == TMO_FEVR)
			continue;
		tsk[id].lefttmo--;
		if (tsk[id].lefttmo > 0)
			continue;
		if (tsk[id].tskwait == TTW_DLY)
			release_wait(id, E_OK);
		else
			release_wait(id, E_TMOUT);
	}
}

/* running_task -- ID of the task that called the current service. */
ID
running_task(void)
{
	return run_tskid[cpu_id()];
}

/* runs_before -- should task a run before task b?                       */
/* Higher priority (smaller number) first; within the same priority, the */
/* one that became ready first.  The running task keeps the order it got */
/* when it became ready, so it stays ahead of tasks of its own priority  */
/* that became ready later: equal priority never preempts.               */
static int
runs_before(T_TSK *a, T_TSK *b)
{
	if (a->tskpri != b->tskpri)
		return a->tskpri < b->tskpri;
	return a->order < b->order;
}

/* schedule -- choose the task to run on this CPU and make it TTS_RUN.   */
/* Only tasks bound to this CPU are candidates.  There is always one:    */
/* each CPU has an idle task at the lowest priority that never waits.    */
ID
schedule(int cpu)
{
	ID	old = run_tskid[cpu];
	ID	best = 0;
	ID	id;

	if (tsk[old].tskstat == TTS_RUN)	/* still runnable: compete */
		tsk[old].tskstat = TTS_RDY;

	for (id = 1; id <= MAX_TSKID; id++) {
		if (tsk[id].cpu != cpu || tsk[id].tskstat != TTS_RDY)
			continue;
		if (best == 0 || runs_before(&tsk[id], &tsk[best]))
			best = id;
	}

	tsk[best].tskstat = TTS_RUN;
	run_tskid[cpu] = best;
	return best;
}

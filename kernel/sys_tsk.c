/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sys_tsk.c -- task management and wakeup services                       */
/*                                                                        */
/* Differences from uITRON 4.0, for brevity (see also README):            */
/*   - IDs, packets and states are assumed valid: no E_ID / E_PAR /       */
/*     E_OBJ / E_NOEXS / E_QOVR checks.                                   */
/*   - TSK_SELF is not accepted.                                          */
/*   - act_tsk on a task that is not dormant is ignored (activation       */
/*     requests are not queued).                                          */
/*   - A task must never return from its function (ext_tsk is not         */
/*     implemented).                                                      */

#include "kernel.h"

/* cre_tsk -- create task tskid.  It runs on the CPU that creates it.    */
ER
sys_cre_tsk(ID tskid, const T_CTSK *pk_ctsk)
{
	tsk[tskid].tskpri = pk_ctsk->itskpri;
	tsk[tskid].cpu = cpu_id();
	tsk[tskid].wupcnt = 0;
	proc_setup(tskid, pk_ctsk);	/* stacks and first register frame */

	if (pk_ctsk->tskatr & TA_ACT)
		make_ready(tskid);
	else
		tsk[tskid].tskstat = TTS_DMT;
	return E_OK;
}

/* act_tsk -- start a dormant task. */
ER
sys_act_tsk(ID tskid)
{
	if (tsk[tskid].tskstat == TTS_DMT)
		make_ready(tskid);
	return E_OK;
}

/* slp_tsk -- wait until another task calls wup_tsk for us.              */
/* A wup_tsk that arrived earlier (wupcnt > 0) is consumed instead, and  */
/* the call returns at once.                                             */
/*                                                                        */
/* When the task does go to sleep, this function still returns E_OK      */
/* right away: c_intr_syscall stores it in the task's saved EAX, and the */
/* task sees it when it is scheduled again after the wakeup.             */
ER
sys_slp_tsk(void)
{
	ID	me = running_task();

	if (tsk[me].wupcnt > 0) {
		tsk[me].wupcnt--;
		return E_OK;
	}
	make_wait(me, TTW_SLP, 0, TMO_FEVR);
	return E_OK;
}

/* wup_tsk -- wake a task sleeping in slp_tsk, or, if it is not asleep,  */
/* remember the request so that its next slp_tsk returns immediately.    */
ER
sys_wup_tsk(ID tskid)
{
	if (tsk[tskid].tskstat == TTS_WAI && tsk[tskid].tskwait == TTW_SLP)
		make_ready(tskid);
	else
		tsk[tskid].wupcnt++;
	return E_OK;
}

/* dly_tsk -- wait dlytim ticks.  The wait ends in sched_tick().         */
/* dlytim = 0 returns at once without waiting (as v0.0.1 did).           */
ER
sys_dly_tsk(RELTIM dlytim)
{
	if (dlytim == 0)
		return E_OK;
	make_wait(running_task(), TTW_DLY, 0, dlytim);
	return E_OK;
}

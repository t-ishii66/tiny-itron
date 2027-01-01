/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sys_sem.c -- semaphores                                                */
/*                                                                        */
/* A semaphore is a counter of resources.  wai_sem takes one, sig_sem    */
/* gives one back.  When none is left, wai_sem waits in the       */
/* semaphore's wait queue (tasks with tskwait == TTW_SEM and wobjid ==    */
/* semid), and sig_sem hands the resource straight to the first of them.  */
/*                                                                        */
/* Not implemented: pol_sem, twai_sem, del_sem, ref_sem, TA_TPRI; no     */
/* E_ID / E_QOVR checks (sig_sem above maxsem just keeps counting).      */

#include "kernel.h"

typedef struct {
	UINT	semcnt;		/* resources left */
} T_SEM;

static T_SEM	sem[MAX_SEMID + 1];

/* cre_sem -- create semaphore semid with isemcnt resources. */
ER
sys_cre_sem(ID semid, const T_CSEM *pk_csem)
{
	sem[semid].semcnt = pk_csem->isemcnt;
	return E_OK;
}

/* sig_sem -- return one resource.  If a task is waiting, it gets the   */
/* resource directly (semcnt stays 0) and becomes ready; its wai_sem    */
/* returns E_OK.  The waiting task may be on the other CPU.             */
ER
sys_sig_sem(ID semid)
{
	ID	waiter = first_waiter(TTW_SEM, semid);

	if (waiter != 0)
		make_ready(waiter);
	else
		sem[semid].semcnt++;
	return E_OK;
}

/* wai_sem -- take one resource, waiting for sig_sem if none is left. */
ER
sys_wai_sem(ID semid)
{
	if (sem[semid].semcnt > 0) {
		sem[semid].semcnt--;
		return E_OK;
	}
	make_wait(running_task(), TTW_SEM, semid);
	return E_OK;		/* seen after sig_sem makes us ready */
}

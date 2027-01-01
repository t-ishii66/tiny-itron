/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sys_sem.c -- semaphores                                                */
/*                                                                        */
/* A semaphore is a counter of resources.  wai_sem / pol_sem take one,    */
/* sig_sem gives one back.  When none is left, wai_sem waits in the       */
/* semaphore's wait queue (tasks with tskwait == TTW_SEM and wobjid ==    */
/* semid), and sig_sem hands the resource straight to the first of them.  */
/*                                                                        */
/* Not implemented: twai_sem, del_sem, ref_sem, TA_TPRI; no E_ID / E_QOVR */
/* checks (sig_sem above maxsem just keeps counting).                     */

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
/* resource directly (semcnt stays 0) and its wai_sem returns E_OK.     */
ER
sys_sig_sem(ID semid)
{
	ID	waiter = first_waiter(TTW_SEM, semid);

	if (waiter != 0)
		release_wait(waiter, E_OK);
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
	make_wait(running_task(), TTW_SEM, semid, TMO_FEVR);
	return E_OK;		/* replaced by sig_sem's release_wait */
}

/* pol_sem -- take one resource if there is one; never waits. */
ER
sys_pol_sem(ID semid)
{
	if (sem[semid].semcnt == 0)
		return E_TMOUT;
	sem[semid].semcnt--;
	return E_OK;
}

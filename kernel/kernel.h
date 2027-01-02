/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* kernel.h -- kernel-internal types, tables and functions                */

#ifndef _KERNEL_H
#define _KERNEL_H

#include "../include/itron.h"

#define MAX_TSKID	16	/* task IDs 1..16 (tsk[0] is unused) */
#define NUM_CPUS	2

/* The demo uses semaphore 1 and data queues 1-4 (the keyboard queue   */
/* and the three queues of the relay); semaphores 2-4 are left for     */
/* experiments.                                                         */
#define MAX_SEMID	4
#define MAX_DTQID	4

/* === Task control block ================================================ */
/* One entry of tsk[] per task ID.  tsk[] is in .bss, so at boot every   */
/* entry is all zero, which means tskstat == TTS_NON ("not created").    */
typedef struct {
	STAT		tskstat;	/* TTS_NON, RDY, RUN or WAI */
	UINT		tskwait;	/* while TTS_WAI: what for (TTW_*) */
	ID		wobjid;		/* ... and on which object (sem or   */
					/* dtq ID; 0 for slp_tsk / dly_tsk)  */
	VP		wait_buf;	/* rcv_dtq: where the datum for this */
					/* waiting task goes                 */
	PRI		tskpri;		/* 1 (highest) .. TMAX_TPRI (lowest) */
	int		cpu;		/* the only CPU this task ever runs on */
	UINT		order;		/* when it joined the ready or a wait   */
					/* "queue"; smaller = earlier (FIFO)    */
	UINT		wupcnt;		/* wup_tsk calls not yet consumed */
	RELTIM		lefttmo;	/* in dly_tsk: ticks still to wait */
	unsigned long	kern_esp;	/* while not running: its saved pt_regs */
					/* frame on its kernel stack (i386)     */
} T_TSK;

extern T_TSK	tsk[MAX_TSKID + 1];
extern ID	run_tskid[NUM_CPUS];	/* task running on each CPU */
extern int	switch_request[NUM_CPUS];

/* === sched.c =========================================================== */
void	make_ready(ID tskid);
void	make_wait(ID tskid, UINT tskwait, ID wobjid);
ID	first_waiter(UINT tskwait, ID wobjid);
ID	running_task(void);
ID	schedule(int cpu);
void	sched_tick(void);

/* === sys_tsk.c ========================================================= */
ER	sys_cre_tsk(ID tskid, const T_CTSK *pk_ctsk);
ER	sys_slp_tsk(void);
ER	sys_wup_tsk(ID tskid);
ER	sys_dly_tsk(RELTIM dlytim);

/* === sys_sem.c, sys_dtq.c ============================================== */
ER	sys_cre_sem(ID semid, const T_CSEM *pk_csem);
ER	sys_sig_sem(ID semid);
ER	sys_wai_sem(ID semid);

ER	sys_cre_dtq(ID dtqid, const T_CDTQ *pk_cdtq);
ER	sys_ipsnd_dtq(ID dtqid, VP_INT data);	/* from an interrupt handler */
ER	sys_rcv_dtq(ID dtqid, VP_INT *p_data);

/* === Provided by i386/ ================================================= */
int	cpu_id(void);					/* smp.c */
void	proc_setup(ID tskid, const T_CTSK *pk_ctsk);	/* proc.c */

#endif

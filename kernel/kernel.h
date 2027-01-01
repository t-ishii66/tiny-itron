/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* kernel.h -- kernel-internal types, tables and functions                */

#ifndef _KERNEL_H
#define _KERNEL_H

#include "../include/itron.h"

#define MAX_TSKID	16	/* task IDs 1..16 (tsk[0] is unused) */
#define NUM_CPUS	2

/* === Task control block ================================================ */
/* One entry of tsk[] per task ID.  tsk[] is in .bss, so at boot every   */
/* entry is all zero, which means tskstat == TTS_NON ("not created").    */
typedef struct {
	STAT		tskstat;	/* TTS_NON, DMT, RDY, RUN or WAI */
	UINT		tskwait;	/* while TTS_WAI: what for (TTW_*) */
	PRI		tskpri;		/* 1 (highest) .. TMAX_TPRI (lowest) */
	int		cpu;		/* the only CPU this task ever runs on */
	UINT		order;		/* when it joined the ready or a wait   */
					/* "queue"; smaller = earlier (FIFO)    */
	UINT		wupcnt;		/* wup_tsk calls not yet consumed */
	TMO		lefttmo;	/* while TTS_WAI: ticks until the wait */
					/* times out, or TMO_FEVR for never     */
	unsigned long	kern_esp;	/* while not running: its saved pt_regs */
					/* frame on its kernel stack (i386)     */
} T_TSK;

extern T_TSK	tsk[MAX_TSKID + 1];
extern ID	run_tskid[NUM_CPUS];	/* task running on each CPU */
extern int	switch_request[NUM_CPUS];

/* === sched.c =========================================================== */
void	make_ready(ID tskid);
void	make_wait(ID tskid, UINT tskwait, TMO tmout);
void	release_wait(ID tskid, ER ercd);
ID	running_task(void);
ID	schedule(int cpu);
void	sched_tick(void);

/* === sys_tsk.c ========================================================= */
ER	sys_cre_tsk(ID tskid, const T_CTSK *pk_ctsk);
ER	sys_act_tsk(ID tskid);
ER	sys_slp_tsk(void);
ER	sys_wup_tsk(ID tskid);
ER	sys_dly_tsk(RELTIM dlytim);

/* === Provided by i386/ ================================================= */
int	cpu_id(void);					/* proc.c */
void	proc_setup(ID tskid, const T_CTSK *pk_ctsk);	/* proc.c */
void	proc_set_return(ID tskid, ER ercd);		/* proc.c */

#endif

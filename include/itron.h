/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* itron.h -- uITRON 4.0 types, constants, function codes and API          */
/*                                                                          */
/* Shared by the kernel and the user tasks.  Names and values follow the   */
/* uITRON 4.0 specification; only the parts this kernel implements are     */
/* defined.                                                                */

#ifndef _ITRON_H
#define _ITRON_H

/* === Data types ========================================================= */

typedef signed char	B;		/* signed 8 bit */
typedef short		H;		/* signed 16 bit */
typedef long		W;		/* signed 32 bit */
typedef unsigned char	UB;		/* unsigned 8 bit */
typedef unsigned short	UH;		/* unsigned 16 bit */
typedef unsigned long	UW;		/* unsigned 32 bit */

typedef void		*VP;		/* pointer to an unknown type */
typedef void		(*FP)();	/* program start address */
typedef int		INT;		/* natural-size signed integer */
typedef unsigned int	UINT;		/* natural-size unsigned integer */
typedef INT		BOOL;
typedef INT		FN;		/* function code */
typedef INT		ER;		/* error code */
typedef INT		ID;		/* object ID */
typedef UINT		ATR;		/* object attribute */
typedef UINT		STAT;		/* object state */
typedef INT		PRI;		/* priority */
typedef UINT		SIZE;		/* memory size */
typedef INT		TMO;		/* timeout (ticks), TMO_FEVR = -1 */
typedef UINT		RELTIM;		/* relative time (ticks) */
typedef INT		VP_INT;		/* pointer or integer */
typedef INT		ER_UINT;	/* error code or unsigned integer */

#define NULL		0
#define TRUE		1
#define FALSE		0

/* === Error codes ======================================================== */

#define E_OK		0		/* success */
#define E_NOSPT		(-9)		/* unsupported function */
#define E_TMOUT		(-50)		/* polling failed or timeout */

/* === Object attributes, states and special IDs ========================= */

#define TA_HLNG		0x00		/* task written in a high-level language */
#define TA_ACT		0x02		/* cre_tsk: start the task right away */

/* Task states (ref_tsk's tskstat) */
#define TTS_NON		0x00		/* not created (0 = all of tsk[] at boot) */
#define TTS_RUN		0x01		/* running on a CPU */
#define TTS_RDY		0x02		/* ready to run */
#define TTS_WAI		0x04		/* waiting */
#define TTS_DMT		0x10		/* dormant: created, not activated */

/* What a waiting task waits for (ref_tsk's tskwait) */
#define TTW_SLP		0x0001		/* slp_tsk: a wakeup request */
#define TTW_DLY		0x0002		/* dly_tsk: time to pass */

/* Timeouts and delays are counted in PIT ticks (HZ = 60, ~16.7 ms).    */
/* (uITRON 4.0 recommends milliseconds; ticks keep the arithmetic out.) */
#define TMO_POL		0		/* do not wait at all */
#define TMO_FEVR	(-1)		/* wait forever */

/* Priorities: 1 is the highest, TMAX_TPRI the lowest */
#define TMIN_TPRI	1
#define TMAX_TPRI	16

/* === Packets ============================================================ */

/* cre_tsk */
typedef struct t_ctsk {
	ATR	tskatr;		/* TA_HLNG, optionally | TA_ACT */
	VP_INT	exinf;		/* passed to the task as its argument */
	FP	task;		/* entry point: void task(VP_INT exinf) */
	PRI	itskpri;	/* initial priority */
	SIZE	stksz;		/* user stack size in bytes */
	VP	stk;		/* user stack, or NULL: the kernel provides one */
} T_CTSK;

/* === Function codes ===================================================== */
/* A user task puts one of these in EAX before int $0x99; the kernel's     */
/* syscall_dispatch() (kernel/syscall.c) selects the service with it.      */
/* uITRON 4.0 assigns negative codes to the standard services and leaves   */
/* the rest to the implementation; -0xe3 and below are this kernel's own   */
/* extended services (the same values as v0.0.1).                          */

#define TFN_CRE_TSK		(-0x05)
#define TFN_ACT_TSK		(-0x07)
#define TFN_SLP_TSK		(-0x11)
#define TFN_WUP_TSK		(-0x13)
#define TFN_DLY_TSK		(-0x19)

#define TFN_EXD_VGA_WRITE	(-0xe3)	/* print_at */
#define TFN_EXD_VGA_DEC		(-0xe4)	/* print_dec_at */

/* === Service calls (user side, lib/lib.c) ============================== */

ER	cre_tsk(ID tskid, const T_CTSK *pk_ctsk);
ER	act_tsk(ID tskid);
ER	slp_tsk(void);
ER	wup_tsk(ID tskid);
ER	dly_tsk(RELTIM dlytim);

#endif

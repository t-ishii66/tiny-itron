/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* lib.c -- user-side entry to the kernel's services                      */
/*                                                                        */
/* User tasks run in ring 3 and cannot call kernel functions directly:    */
/* the kernel's code and data are ring 0 only.  Every service below       */
/* therefore goes through call_kernel(), which raises software interrupt  */
/* 0x99.  The CPU switches to ring 0 and enters intr_syscall (intr.s),    */
/* which hands the saved registers to syscall_dispatch() (kernel/         */
/* syscall.c).                                                            */
/*                                                                        */
/* Register convention for int $0x99:                                     */
/*                                                                        */
/*   EAX  function code (TFN_*)         EAX  return value (on the way back)*/
/*   EBX  argument 1                                                      */
/*   ECX  argument 2                                                      */
/*   EDX  argument 3                                                      */
/*   ESI  argument 4                                                      */
/*   EDI  argument 5                                                      */

#include "../include/itron.h"
#include "../include/exd.h"

/* call_kernel -- load the registers above and execute int $0x99.        */
/* The constraints "a", "b", "c", "d", "S", "D" tell GCC to put each     */
/* value in EAX, EBX, ECX, EDX, ESI and EDI; "=a" reads EAX back.        */
/* "memory" tells GCC that the kernel may read or write memory the       */
/* arguments point to, so it must not cache such memory in registers.   */
static ER_UINT
call_kernel(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3, VP_INT a4, VP_INT a5)
{
	ER_UINT	ret;

	__asm__ volatile ("int $0x99"
		: "=a"(ret)
		: "a"(fncd), "b"(a1), "c"(a2), "d"(a3), "S"(a4), "D"(a5)
		: "memory");
	return ret;
}

/* === Task management (itron.h) ======================================== */

ER
cre_tsk(ID tskid, const T_CTSK *pk_ctsk)
{
	return call_kernel(TFN_CRE_TSK, tskid, (VP_INT)pk_ctsk, 0, 0, 0);
}

ER
act_tsk(ID tskid)
{
	return call_kernel(TFN_ACT_TSK, tskid, 0, 0, 0, 0);
}

ER
slp_tsk(void)
{
	return call_kernel(TFN_SLP_TSK, 0, 0, 0, 0, 0);
}

ER
wup_tsk(ID tskid)
{
	return call_kernel(TFN_WUP_TSK, tskid, 0, 0, 0, 0);
}

ER
dly_tsk(RELTIM dlytim)
{
	return call_kernel(TFN_DLY_TSK, dlytim, 0, 0, 0, 0);
}

/* === Semaphores, data queues, message buffers (itron.h) =============== */

ER
cre_sem(ID semid, const T_CSEM *pk_csem)
{
	return call_kernel(TFN_CRE_SEM, semid, (VP_INT)pk_csem, 0, 0, 0);
}

ER
sig_sem(ID semid)
{
	return call_kernel(TFN_SIG_SEM, semid, 0, 0, 0, 0);
}

ER
wai_sem(ID semid)
{
	return call_kernel(TFN_WAI_SEM, semid, 0, 0, 0, 0);
}

ER
pol_sem(ID semid)
{
	return call_kernel(TFN_POL_SEM, semid, 0, 0, 0, 0);
}

ER
cre_dtq(ID dtqid, const T_CDTQ *pk_cdtq)
{
	return call_kernel(TFN_CRE_DTQ, dtqid, (VP_INT)pk_cdtq, 0, 0, 0);
}

ER
rcv_dtq(ID dtqid, VP_INT *p_data)
{
	return call_kernel(TFN_RCV_DTQ, dtqid, (VP_INT)p_data, 0, 0, 0);
}

ER
cre_mbf(ID mbfid, const T_CMBF *pk_cmbf)
{
	return call_kernel(TFN_CRE_MBF, mbfid, (VP_INT)pk_cmbf, 0, 0, 0);
}

ER
psnd_mbf(ID mbfid, VP msg, UINT msgsz)
{
	return call_kernel(TFN_PSND_MBF, mbfid, (VP_INT)msg, msgsz, 0, 0);
}

ER_UINT
trcv_mbf(ID mbfid, VP msg, TMO tmout)
{
	return call_kernel(TFN_TRCV_MBF, mbfid, (VP_INT)msg, tmout, 0, 0);
}

/* === Extended services (exd.h) ======================================== */

void
print_at(int row, int col, const char *s, UB attr)
{
	call_kernel(TFN_EXD_VGA_WRITE, row, col, (VP_INT)s, attr, 0);
}

void
print_dec_at(int row, int col, UW n, int width, UB attr)
{
	call_kernel(TFN_EXD_VGA_DEC, row, col, n, width, attr);
}

void
fill_at(int row, int col, int count, char c, UB attr)
{
	call_kernel(TFN_EXD_VGA_FILL, row, col, count, c, attr);
}

void
set_key_dtq(ID dtqid)
{
	call_kernel(TFN_EXD_SET_KEY_DTQ, dtqid, 0, 0, 0, 0);
}

void
clear_screen(void)
{
	call_kernel(TFN_EXD_VGA_CLEAR, 0, 0, 0, 0, 0);
}

void
set_cursor(int row, int col)
{
	call_kernel(TFN_EXD_VGA_CURSOR, row, col, 0, 0, 0);
}

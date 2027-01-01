/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* syscall.c -- function code -> service                                  */
/*                                                                        */
/* c_intr_syscall() (i386/interrupt.c) calls syscall_dispatch() with the  */
/* registers the user task loaded before int $0x99 (see lib/lib.c).       */
/* The switch below is the whole "system call table": one case per        */
/* service this kernel implements.                                        */

#include "kernel.h"
#include "../i386/video.h"

/* === Extended services ================================================ */

static ER
sys_print_at(int row, int col, const char *s, UB attr)
{
	video_write_at(row, col, s, attr);
	return E_OK;
}

static ER
sys_print_dec_at(int row, int col, UW n, int width, UB attr)
{
	video_write_dec_at(row, col, n, width, attr);
	return E_OK;
}

static ER
sys_fill_at(int row, int col, int count, char c, UB attr)
{
	video_fill_at(row, col, count, c, attr);
	return E_OK;
}

/* Clears the whole screen, exactly as at boot. */
static ER
sys_clear_screen(void)
{
	video_init();
	return E_OK;
}

static ER
sys_set_cursor(int row, int col)
{
	video_set_cursor(row, col);
	return E_OK;
}

extern ID	key_dtq_id;	/* i386/keyboard.c */

static ER
sys_set_key_dtq(ID dtqid)
{
	key_dtq_id = dtqid;
	return E_OK;
}

/* === Dispatch ========================================================= */

/* The arguments arrive as raw register values; each case casts them to  */
/* the types its service expects.                                        */
ER_UINT
syscall_dispatch(FN fncd, VP_INT a1, VP_INT a2, VP_INT a3, VP_INT a4,
		 VP_INT a5)
{
	switch (fncd) {
	case TFN_CRE_TSK:
		return sys_cre_tsk(a1, (const T_CTSK *)a2);
	case TFN_ACT_TSK:
		return sys_act_tsk(a1);
	case TFN_SLP_TSK:
		return sys_slp_tsk();
	case TFN_WUP_TSK:
		return sys_wup_tsk(a1);
	case TFN_DLY_TSK:
		return sys_dly_tsk(a1);

	case TFN_CRE_SEM:
		return sys_cre_sem(a1, (const T_CSEM *)a2);
	case TFN_SIG_SEM:
		return sys_sig_sem(a1);
	case TFN_WAI_SEM:
		return sys_wai_sem(a1);
	case TFN_POL_SEM:
		return sys_pol_sem(a1);

	case TFN_CRE_DTQ:
		return sys_cre_dtq(a1, (const T_CDTQ *)a2);
	case TFN_RCV_DTQ:
		return sys_rcv_dtq(a1, (VP_INT *)a2);

	case TFN_CRE_MBF:
		return sys_cre_mbf(a1, (const T_CMBF *)a2);
	case TFN_PSND_MBF:
		return sys_psnd_mbf(a1, (VP)a2, a3);
	case TFN_TRCV_MBF:
		return sys_trcv_mbf(a1, (VP)a2, a3);

	case TFN_EXD_VGA_WRITE:
		return sys_print_at(a1, a2, (const char *)a3, a4);
	case TFN_EXD_VGA_DEC:
		return sys_print_dec_at(a1, a2, a3, a4, a5);
	case TFN_EXD_VGA_CLEAR:
		return sys_clear_screen();
	case TFN_EXD_VGA_CURSOR:
		return sys_set_cursor(a1, a2);
	case TFN_EXD_VGA_FILL:
		return sys_fill_at(a1, a2, a3, a4, a5);
	case TFN_EXD_SET_KEY_DTQ:
		return sys_set_key_dtq(a1);
	default:
		return E_NOSPT;
	}
}

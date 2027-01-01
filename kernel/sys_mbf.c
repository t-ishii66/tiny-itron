/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sys_mbf.c -- message buffers                                           */
/*                                                                        */
/* A message buffer carries variable-length byte messages.  Unlike a data */
/* queue it copies the bytes: the sender's buffer can be reused as soon   */
/* as psnd_mbf returns.  Messages are kept in a ring of mbfsz bytes, each */
/* one as its size (a UINT) followed by its bytes:                        */
/*                                                                        */
/*   ┌────────┬───────┬────────┬─────┬──────────────┐                     */
/*   │ size 5 │ hello │ size 2 │ hi  │   (free)     │                     */
/*   └────────┴───────┴────────┴─────┴──────────────┘                     */
/*   ▲ head (oldest message)          ▲ head + used  (both wrap at mbfsz) */
/*                                                                        */
/* In the demo the keyboard task sends each typed line with psnd_mbf and  */
/* Task 1 receives it with trcv_mbf.                                      */
/*                                                                        */
/* Not implemented: snd_mbf / tsnd_mbf (waiting senders), rcv_mbf /       */
/* prcv_mbf (use trcv_mbf with TMO_FEVR / TMO_POL), del_mbf, ref_mbf,    */
/* TA_TPRI; no E_ID / E_PAR checks (msgsz > maxmsz is not detected).     */

#include "kernel.h"

/* Storage for a buffer created with mbf == NULL; mbfsz must not exceed */
/* this.  The demo's line buffer uses all 256 bytes.                    */
#define MBF_AREA_BYTES	256

typedef struct {
	UB	*area;		/* ring of mbfsz bytes */
	SIZE	mbfsz;
	UINT	head;		/* offset of the oldest message */
	UINT	used;		/* bytes in use */
} T_MBF;

static T_MBF	mbf[MAX_MBFID + 1];
static UB	mbf_area[MAX_MBFID + 1][MBF_AREA_BYTES];

/* copy_bytes -- memcpy (there is no C library in the kernel). */
static void
copy_bytes(UB *to, const UB *from, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		to[i] = from[i];
}

/* ring_put / ring_get -- append n bytes at the tail, or take n bytes   */
/* from the head, wrapping around the end of the ring.                  */
static void
ring_put(T_MBF *b, const UB *from, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		b->area[(b->head + b->used + i) % b->mbfsz] = from[i];
	b->used += n;
}

static void
ring_get(T_MBF *b, UB *to, UINT n)
{
	UINT	i;

	for (i = 0; i < n; i++)
		to[i] = b->area[(b->head + i) % b->mbfsz];
	b->head = (b->head + n) % b->mbfsz;
	b->used -= n;
}

/* cre_mbf -- create message buffer mbfid with mbfsz bytes of storage. */
ER
sys_cre_mbf(ID mbfid, const T_CMBF *pk_cmbf)
{
	if (pk_cmbf->mbf != NULL)
		mbf[mbfid].area = pk_cmbf->mbf;
	else
		mbf[mbfid].area = mbf_area[mbfid];
	mbf[mbfid].mbfsz = pk_cmbf->mbfsz;
	mbf[mbfid].head = 0;
	mbf[mbfid].used = 0;
	return E_OK;
}

/* psnd_mbf -- send a message without waiting.  A waiting receiver gets */
/* the bytes copied straight into its buffer, and its trcv_mbf returns  */
/* msgsz.  Otherwise the message is stored; no room: E_TMOUT.           */
ER
sys_psnd_mbf(ID mbfid, VP msg, UINT msgsz)
{
	T_MBF	*b = &mbf[mbfid];
	ID	waiter = first_waiter(TTW_RMBF, mbfid);

	if (waiter != 0) {
		copy_bytes(tsk[waiter].wait_buf, msg, msgsz);
		release_wait(waiter, msgsz);
		return E_OK;
	}
	if (b->used + sizeof(UINT) + msgsz > b->mbfsz)
		return E_TMOUT;
	ring_put(b, (UB *)&msgsz, sizeof(UINT));
	ring_put(b, msg, msgsz);
	return E_OK;
}

/* trcv_mbf -- receive the oldest message into msg and return its size. */
/* If there is none: TMO_POL returns E_TMOUT at once; otherwise the     */
/* task waits up to tmout ticks (TMO_FEVR: forever) for psnd_mbf, and   */
/* sched_tick() ends the wait with E_TMOUT when the time runs out.      */
ER_UINT
sys_trcv_mbf(ID mbfid, VP msg, TMO tmout)
{
	T_MBF	*b = &mbf[mbfid];
	ID	me = running_task();
	UINT	msgsz;

	if (b->used > 0) {
		ring_get(b, (UB *)&msgsz, sizeof(UINT));
		ring_get(b, msg, msgsz);
		return msgsz;
	}
	if (tmout == TMO_POL)
		return E_TMOUT;
	tsk[me].wait_buf = msg;
	make_wait(me, TTW_RMBF, mbfid, tmout);
	return E_OK;		/* replaced by psnd_mbf or sched_tick */
}

/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* sys_dtq.c -- data queues                                               */
/*                                                                        */
/* A data queue carries one-word data (VP_INT) from senders to receivers  */
/* in FIFO order.  The data wait in a ring buffer of dtqcnt words:        */
/*                                                                        */
/*        head (oldest)                                                   */
/*          ▼                                                             */
/*   ┌───┬───┬───┬───┬───┬───┐   count = 3: data[2], data[3], data[4]     */
/*   │   │   │ a │ b │ c │   │   the next datum goes to                   */
/*   └───┴───┴───┴───┴───┴───┘   (head + count) % dtqcnt = 5              */
/*     0   1   2   3   4   5                                              */
/*                                                                        */
/* In the demo the keyboard interrupt handler sends characters with       */
/* ipsnd_dtq and the keyboard task receives them with rcv_dtq.            */
/*                                                                        */
/* Not implemented: snd_dtq / psnd_dtq / trcv_dtq and friends, del_dtq,  */
/* ref_dtq, TA_TPRI, dtqcnt = 0; no E_ID checks.                         */

#include "kernel.h"

/* Storage for a queue created with dtq == NULL; dtqcnt must not exceed */
/* this.  The demo's keyboard queue uses all 16 words.                  */
#define DTQ_AREA_WORDS	16

typedef struct {
	VP_INT	*data;		/* ring buffer of dtqcnt words */
	UINT	dtqcnt;
	UINT	head;		/* index of the oldest datum */
	UINT	count;		/* data in the buffer */
} T_DTQ;

static T_DTQ	dtq[MAX_DTQID + 1];
static VP_INT	dtq_area[MAX_DTQID + 1][DTQ_AREA_WORDS];

/* cre_dtq -- create data queue dtqid holding up to dtqcnt data. */
ER
sys_cre_dtq(ID dtqid, const T_CDTQ *pk_cdtq)
{
	if (pk_cdtq->dtq != NULL)
		dtq[dtqid].data = pk_cdtq->dtq;
	else
		dtq[dtqid].data = dtq_area[dtqid];
	dtq[dtqid].dtqcnt = pk_cdtq->dtqcnt;
	dtq[dtqid].head = 0;
	dtq[dtqid].count = 0;
	return E_OK;
}

/* ipsnd_dtq -- send one datum without waiting (from an interrupt       */
/* handler).  A waiting receiver gets it directly; otherwise it goes to */
/* the tail of the ring buffer.  A full buffer drops it: E_TMOUT.       */
ER
sys_ipsnd_dtq(ID dtqid, VP_INT data)
{
	T_DTQ	*q = &dtq[dtqid];
	ID	waiter = first_waiter(TTW_RDTQ, dtqid);

	if (waiter != 0) {
		*(VP_INT *)tsk[waiter].wait_buf = data;
		release_wait(waiter, E_OK);
		return E_OK;
	}
	if (q->count == q->dtqcnt)
		return E_TMOUT;
	q->data[(q->head + q->count) % q->dtqcnt] = data;
	q->count++;
	return E_OK;
}

/* rcv_dtq -- receive the oldest datum, waiting for one if the queue is */
/* empty.  While waiting, the sender stores the datum through wait_buf. */
ER
sys_rcv_dtq(ID dtqid, VP_INT *p_data)
{
	T_DTQ	*q = &dtq[dtqid];
	ID	me = running_task();

	if (q->count > 0) {
		*p_data = q->data[q->head];
		q->head = (q->head + 1) % q->dtqcnt;
		q->count--;
		return E_OK;
	}
	tsk[me].wait_buf = p_data;
	make_wait(me, TTW_RDTQ, dtqid, TMO_FEVR);
	return E_OK;		/* replaced by ipsnd_dtq's release_wait */
}

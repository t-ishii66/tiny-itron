/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* proc.c -- the i386 side of tasks: stacks, first frame, context switch  */
/*                                                                        */
/* Every task has two stacks:                                             */
/*   user stack   used while the task runs in ring 3                      */
/*   kernel stack used by the CPU and SAVE_ALL when the task is           */
/*                interrupted or makes a system call (TSS.esp0)           */
/*                                                                        */
/* While a task is not running, the top of its kernel stack holds the     */
/* pt_regs frame saved when it last entered the kernel, and               */
/* tsk[].kern_esp points at that frame.  Switching tasks is just running  */
/* RESTORE_ALL + iret on a different task's frame.                        */

#include "../kernel/kernel.h"
#include "x86.h"
#include "interrupt.h"

#define STACK_WORDS	1024		/* 4 KB per stack */

void start_task(struct pt_regs *frame);	/* intr.s, never returns */

static unsigned long kernel_stack[MAX_TSKID + 1][STACK_WORDS];
/* The user stacks must be reachable from ring 3, so they go to the user */
/* pages (kernel.ld puts .bss.user_stack there; a name starting with     */
/* ".bss." keeps it zero-filled and out of the binary).  The kernel      */
/* stacks stay in kernel pages.                                          */
static unsigned long user_stack[MAX_TSKID + 1][STACK_WORDS]
	__attribute__((section(".bss.user_stack")));

static unsigned long
kernel_stack_top(ID tskid)
{
	return (unsigned long)&kernel_stack[tskid][STACK_WORDS];
}

/* proc_setup -- prepare a new task so that switch_task() can start it.  */
/*                                                                        */
/* The kernel stack gets a pt_regs frame that looks as if the task had   */
/* been interrupted at its first instruction; RESTORE_ALL + iret on it   */
/* enters the task in ring 3.  The user stack gets what a C function     */
/* expects on entry: return address, then its argument (exinf).          */
/*                                                                        */
/*   kernel stack                      user stack                         */
/*   ┌─────────────┐ ← top (esp0)      ┌─────────────┐ ← top              */
/*   │ pt_regs:    │                   │ exinf       │  argument          */
/*   │  ss, esp ───┼──────────────────▶│ 0           │  return address    */
/*   │  eflags, cs │                   └─────────────┘                    */
/*   │  eip = task │                                                      */
/*   │  eax..es    │                                                      */
/*   └─────────────┘ ← kern_esp                                           */
/*                                                                        */
/* The return address 0 means "never return": ext_tsk is not            */
/* implemented, and the demo tasks all loop forever.  A task that does   */
/* return jumps to 0, which is not mapped (page.c): #PF, and the kernel  */
/* stops with a message instead of running garbage.                      */
void
proc_setup(ID tskid, const T_CTSK *pk_ctsk)
{
	struct pt_regs	*frame = (struct pt_regs *)kernel_stack_top(tskid) - 1;
	unsigned long	*usp;

	if (pk_ctsk->stk != NULL)
		usp = (unsigned long *)((char *)pk_ctsk->stk + pk_ctsk->stksz);
	else
		usp = &user_stack[tskid][STACK_WORDS];
	usp--;
	*usp = pk_ctsk->exinf;			/* argument */
	usp--;
	*usp = 0;				/* return address */

	frame->es = SEL_UDATA;
	frame->ds = SEL_UDATA;
	frame->edi = 0;
	frame->esi = 0;
	frame->ebp = 0;
	frame->ebx = 0;
	frame->edx = 0;
	frame->ecx = 0;
	frame->eax = 0;
	frame->eip = (unsigned long)pk_ctsk->task;
	frame->cs = SEL_UCODE;		/* RPL 3: iret drops to ring 3 */
	frame->eflags = 0x202;		/* IF = 1 (bit 9); bit 1 is always 1 */
	frame->esp = (unsigned long)usp;
	frame->ss = SEL_UDATA;

	tsk[tskid].kern_esp = (unsigned long)frame;
}

/* proc_set_return -- make a waiting task's service call return ercd.   */
/* The task's registers sit in the frame tsk[].kern_esp points at; the   */
/* EAX slot there is what RESTORE_ALL will load when the task resumes.   */
void
proc_set_return(ID tskid, ER ercd)
{
	struct pt_regs	*frame = (struct pt_regs *)tsk[tskid].kern_esp;

	frame->eax = ercd;
}

/* switch_task -- called by intr_return (intr.s) on the way out of every */
/* interrupt and system call, with the frame of the task that entered    */
/* the kernel.  It returns the frame to resume: the same one, or another */
/* task's.  intr_return loads the result into ESP, so returning a        */
/* different frame IS the context switch.                                */
struct pt_regs *
switch_task(struct pt_regs *frame)
{
	int	cpu = cpu_id();
	ID	old = run_tskid[cpu];
	ID	new;

	if (!switch_request[cpu])
		return frame;		/* nothing changed: resume the same task */
	switch_request[cpu] = 0;

	tsk[old].kern_esp = (unsigned long)frame;
	new = schedule(cpu);

	/* The next interrupt from ring 3 must use the new task's stack. */
	tss_set_esp0(cpu, kernel_stack_top(new));
	return (struct pt_regs *)tsk[new].kern_esp;
}

/* run_first_task -- leave main() and start scheduling on this CPU.      */
/* The caller holds the kernel lock; intr_resume drops it just before   */
/* RESTORE_ALL, as on every other way out of the kernel.                */
void
run_first_task(int cpu)
{
	ID	first = schedule(cpu);

	tss_set_esp0(cpu, kernel_stack_top(first));
	start_task((struct pt_regs *)tsk[first].kern_esp);
}

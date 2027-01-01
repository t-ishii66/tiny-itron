/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* smp.c -- Local APIC, starting CPU 1, APIC timer, the kernel lock       */
/*                                                                        */
/* Every CPU has its own Local APIC (Advanced Programmable Interrupt      */
/* Controller).  Its registers are memory-mapped at 0xFEE00000 -- the     */
/* same address on every CPU, but each CPU sees its own APIC there.  This */
/* kernel uses it for four things:                                        */
/*   - the APIC ID, to tell the CPUs apart (cpu_id)                       */
/*   - the ICR, to send INIT and STARTUP to CPU 1 (smp_start_ap)          */
/*   - the APIC timer, a periodic interrupt on each CPU (apic_timer_init) */
/*   - EOI for the APIC timer (c_intr_apic_timer)                         */
/* External IRQs (PIT, keyboard) still come through the PIC, to CPU 0.    */

#include "../kernel/kernel.h"
#include "x86.h"
#include "interrupt.h"
#include "smp.h"

/* Local APIC registers (offsets from 0xFEE00000, Intel SDM vol. 3, 10.4) */
#define LAPIC_BASE	0xfee00000
#define LAPIC_ID	0x020	/* bits 24-31: APIC ID */
#define LAPIC_EOI	0x0b0	/* write 0: end of interrupt */
#define LAPIC_SVR	0x0f0	/* spurious vector register, bit 8 = enable */
#define LAPIC_ICR_LOW	0x300	/* interrupt command: writing it sends an IPI */
#define LAPIC_LVT_TIMER	0x320	/* timer: vector and mode */
#define LAPIC_TIMER_INIT 0x380	/* timer: count to load */
#define LAPIC_TIMER_DIV	0x3e0	/* timer: clock divider */

#define SVR_ENABLE	0x100	/* the APIC is off until this bit is set */

/* ICR values.  "All excluding self" means CPU 1 when CPU 0 sends it;    */
/* with it the destination field (ICR high) is not needed.              */
#define ICR_ALL_BUT_SELF 0x000c0000
#define ICR_INIT	0x00004500	/* INIT, level assert */
#define ICR_STARTUP	0x00004600	/* STARTUP (SIPI); low 8 bits = page */

/* The AP starts in real mode at CS:IP = (page * 0x100):0, that is at  */
/* physical page * 0x1000.  Page 3 = 0x3000, where start.s is loaded.  */
#define SIPI_PAGE	0x03

/* APIC timer: the count runs down at (bus clock / 16) and reloads.    */
/* QEMU's APIC bus clock is 1 GHz, so 0x80000 (524,288) gives          */
/* 524288 * 16 ns = ~8.4 ms, about 120 interrupts a second (v0.0.1's   */
/* values).  On real hardware the period depends on the bus clock.     */
#define TIMER_DIV_16	0x03
#define TIMER_PERIODIC	0x20000
#define TIMER_COUNT	0x80000

/* Spurious-interrupt vector (the SVR needs one).  0xff: the low four  */
/* bits must be 1111 on older CPUs.  It goes to intr_unexpected.       */
#define VECT_SPURIOUS	0xff

/* start.s.  volatile: the store must reach memory before the INIT /    */
/* STARTUP writes below, or the AP could still read 0.                  */
extern volatile int	cpu_num;

static volatile unsigned long *
lapic_reg(unsigned long offset)
{
	return (volatile unsigned long *)(LAPIC_BASE + offset);
}

/* cpu_id -- 0 on the BSP, 1 on the AP (QEMU numbers the APIC IDs 0, 1). */
int
cpu_id(void)
{
	return *lapic_reg(LAPIC_ID) >> 24;
}

/* lapic_init -- enable this CPU's Local APIC. */
void
lapic_init(void)
{
	*lapic_reg(LAPIC_SVR) = SVR_ENABLE | VECT_SPURIOUS;
}

/* apic_timer_init -- start this CPU's periodic APIC timer.            */
/* It raises VECT_APIC_TIMER on the same CPU every ~8.4 ms.            */
void
apic_timer_init(void)
{
	*lapic_reg(LAPIC_TIMER_DIV) = TIMER_DIV_16;
	*lapic_reg(LAPIC_LVT_TIMER) = TIMER_PERIODIC | VECT_APIC_TIMER;
	*lapic_reg(LAPIC_TIMER_INIT) = TIMER_COUNT;
}

/* c_intr_apic_timer -- APIC timer (called from intr_apic_timer).        */
/* It does nothing but EOI.  What matters is the way out: intr_return   */
/* calls switch_task(), so a CPU notices switch_request -- set, say,    */
/* when the other CPU woke one of its tasks -- within ~8.4 ms.  Without */
/* this, CPU 1, which gets no PIC interrupts, would switch tasks only   */
/* when its own tasks make system calls.                                */
void
c_intr_apic_timer(void)
{
	*lapic_reg(LAPIC_EOI) = 0;
}

/* delay -- a rough busy wait for the gaps the startup protocol asks    */
/* for (10 ms after INIT, 200 us after STARTUP).  Not calibrated: QEMU */
/* needs no wait at all, and the count is ample for any CPU we target. */
static void
delay(void)
{
	volatile int	i;

	for (i = 0; i < 1000000; i++)
		;
}

/* smp_start_ap -- wake CPU 1 (the AP).                                  */
/*                                                                        */
/* After power-on the AP sleeps, waiting for an INIT and a STARTUP       */
/* message from another APIC.  STARTUP makes it begin in real mode at    */
/* 0x3000 -- the same start.s the BSP ran.  start.s sees cpu_num == 1    */
/* and sends it to ap_main() on its own stack.  The sequence INIT,       */
/* STARTUP, STARTUP is the one in Intel's MultiProcessor Specification.  */
void
smp_start_ap(void)
{
	cpu_num = 1;

	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_INIT;
	delay();
	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_STARTUP | SIPI_PAGE;
	delay();
	*lapic_reg(LAPIC_ICR_LOW) = ICR_ALL_BUT_SELF | ICR_STARTUP | SIPI_PAGE;
	delay();
}

/* === The kernel lock ================================================== */
/*                                                                        */
/* One lock for all kernel data (a "Big Kernel Lock").  Each CPU takes it */
/* right after entering the kernel and drops it just before RESTORE_ALL   */
/* (intr.s), so at most one CPU at a time runs kernel code.  Interrupts   */
/* are off in the kernel, so the holder is never interrupted; the other   */
/* CPU simply spins until it is free.                                     */

static volatile int	kernel_lk;	/* 0 = free, 1 = held */

/* xchg -- store value in *lock and return the old value, as one step.   */
/* xchgl with a memory operand is atomic across CPUs (the CPU locks the  */
/* bus for it), so if two CPUs race, exactly one of them reads 0.        */
static int
xchg(volatile int *lock, int value)
{
	__asm__ volatile ("xchgl %0, %1"
		: "+r"(value), "+m"(*lock)
		:
		: "memory");
	return value;
}

void
kernel_lock(void)
{
	while (xchg(&kernel_lk, 1) != 0)
		;			/* the other CPU holds it: wait */
}

void
kernel_unlock(void)
{
	xchg(&kernel_lk, 0);
}

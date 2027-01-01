/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* smp.h -- Local APIC, CPU 1 startup, APIC timer, kernel lock (smp.c)    */

#ifndef _SMP_H
#define _SMP_H

/* APIC timer vector, the same on both CPUs.  Any free vector >= 32;   */
/* 0x9a is v0.0.1's value.                                             */
#define VECT_APIC_TIMER	0x9a

void lapic_init(void);
void apic_timer_init(void);
void smp_start_ap(void);
void kernel_lock(void);
void kernel_unlock(void);

#endif

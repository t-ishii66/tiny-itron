/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* x86.h -- i386 definitions shared by the kernel's C files               */

#ifndef _X86_H
#define _X86_H

/* GDT selectors (index * 8 + RPL).  The GDT itself is in start.s.        */
#define SEL_KCODE	0x08	/* kernel code, ring 0 */
#define SEL_KDATA	0x10	/* kernel data/stack, ring 0 */
#define SEL_UCODE	0x1b	/* user code, ring 3 (0x18 | RPL 3) */
#define SEL_UDATA	0x23	/* user data/stack, ring 3 (0x20 | RPL 3) */
#define SEL_TSS0	0x28	/* TSS of CPU 0 (CPU 1: SEL_TSS0 + 8) */

/* inb / outb -- read / write one byte of I/O port space.                 */
/* The x86 has a separate 64 K "port" address space for devices such as  */
/* the PIC and the PIT; only the in/out instructions can reach it, so C  */
/* needs these two small inline-assembly wrappers.                        */
static inline unsigned char
inb(unsigned short port)
{
	unsigned char	val;

	__asm__ volatile ("inb %1, %0" : "=a"(val) : "Nd"(port));
	return val;
}

static inline void
outb(unsigned short port, unsigned char val)
{
	__asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

#endif

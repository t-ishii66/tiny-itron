/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* page.c -- paging: identity map, kernel pages protected from ring 3     */
/*                                                                        */
/* With paging on, every address goes through two tables:                 */
/*                                                                        */
/*   linear address  [ 31..22 | 21..12 | 11..0 ]                          */
/*                      │        │        └─ offset in the 4 KB page      */
/*                      │        └─ index in the page table (PTE)         */
/*                      └─ index in the page directory (PDE)              */
/*                                                                        */
/*   CR3 ──▶ page_dir[1024] ──PDE──▶ page table[1024] ──PTE──▶ 4 KB page  */
/*                                                                        */
/* This kernel maps every page to the same physical address ("identity    */
/* map"), so addresses do not change when paging is turned on.  What      */
/* paging adds is protection: a PTE without the U/S bit can be used only  */
/* by ring 0.  A ring-3 access to such a page -- or to an address with no */
/* mapping -- is a page fault (#PF, vector 14).                           */
/*                                                                        */
/*   0x000000 - 0x000FFF  not mapped (catches NULL and "return to 0")     */
/*   0x001000 - 0x7FFFFF  kernel pages, except:                           */
/*     __user_start - __user_end   user pages (kernel.ld)                 */
/*   0xFEE00000           Local APIC registers (smp.c), kernel            */
/*   everything else      not mapped                                      */

#include "../kernel/kernel.h"

#define PAGE_SIZE	4096
#define ENTRIES		1024		/* entries in a directory or a table */

/* PDE / PTE flag bits (Intel SDM vol. 3, 4.3) */
#define PG_PRESENT	0x001
#define PG_WRITE	0x002		/* writable */
#define PG_USER		0x004		/* U/S: ring 3 may use it */
#define PG_NOCACHE	0x010		/* PCD: device registers, not memory */

/* 0 - 8 MB: all the kernel uses lies below 0x7A0000 (CPU 0's boot     */
/* stack, 03-boot.md).  Each page table covers 1024 * 4 KB = 4 MB.        */
#define LOW_TABLES	2

#define LAPIC_BASE	0xfee00000

/* Both tables must start on a 4 KB boundary: PDEs and CR3 keep only   */
/* bits 31-12 of their address.                                        */
static unsigned long page_dir[ENTRIES] __attribute__((aligned(PAGE_SIZE)));
static unsigned long low_table[LOW_TABLES][ENTRIES]
	__attribute__((aligned(PAGE_SIZE)));
static unsigned long lapic_table[ENTRIES] __attribute__((aligned(PAGE_SIZE)));

extern char	__user_start[], __user_end[];	/* kernel.ld */

/* paging_init -- build the tables (CPU 0, once).  .bss is already 0, */
/* so every entry not set here is "not present".                      */
void
paging_init(void)
{
	unsigned long	addr;
	unsigned long	flags;
	int		t, i;

	for (t = 0; t < LOW_TABLES; t++) {
		for (i = 0; i < ENTRIES; i++) {
			addr = (t * ENTRIES + i) * PAGE_SIZE;
			if (addr == 0)
				continue;		/* page 0 stays unmapped */
			flags = PG_PRESENT | PG_WRITE;
			if (addr >= (unsigned long)__user_start
			    && addr < (unsigned long)__user_end)
				flags |= PG_USER;
			low_table[t][i] = addr | flags;
		}
		/* The directory entry allows everything; the PTE decides. */
		page_dir[t] = (unsigned long)low_table[t]
			      | PG_PRESENT | PG_WRITE | PG_USER;
	}

	/* The Local APIC page: directory entry 0x3FB (bits 31-22), table  */
	/* entry 0x200 (bits 21-12).  Uncached, because reads and writes   */
	/* there are commands to the APIC, not memory.                     */
	lapic_table[(LAPIC_BASE >> 12) & 0x3ff] =
		LAPIC_BASE | PG_PRESENT | PG_WRITE | PG_NOCACHE;
	page_dir[LAPIC_BASE >> 22] = (unsigned long)lapic_table
				     | PG_PRESENT | PG_WRITE;
}

#define CR0_PG		0x80000000	/* bit 31: paging */
#define CR0_CD		0x40000000	/* bit 30: cache disable */
#define CR0_NW		0x20000000	/* bit 29: not write-through */

/* paging_enable -- turn paging on for this CPU (each CPU).           */
/* CR3 = the page directory, then CR0.PG.  The identity map means the */
/* next instruction is fetched from the same address.                 */
/*                                                                    */
/* CD and NW are cleared as well: the AP comes out of INIT with both  */
/* set, i.e. with its caches off (the BIOS has already cleared them   */
/* on the BSP).  QEMU does not care; real hardware would run CPU 1   */
/* very slowly.                                                       */
void
paging_enable(void)
{
	unsigned long	cr0;

	__asm__ volatile ("movl %0, %%cr3" : : "r"(page_dir));
	__asm__ volatile ("movl %%cr0, %0" : "=r"(cr0));
	cr0 = (cr0 | CR0_PG) & ~(CR0_CD | CR0_NW);
	__asm__ volatile ("movl %0, %%cr0" : : "r"(cr0));
}

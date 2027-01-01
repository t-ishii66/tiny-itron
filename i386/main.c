/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* main.c -- C entry point, called from start.s on each CPU              */
/*                                                                        */
/* Step 2 of the v0.1.0 rewrite: boot, VGA output, IDT, PIC and PIT.      */
/* Tasks and the second CPU are added in later steps.                     */

#include "video.h"
#include "interrupt.h"

int
main(void)
{
	unsigned long	last_second = 0;

	video_init();
	printk("TinyITRON/386 for PC/AT (SMP)\n");
	printk("Copyright (c) 2000-2026 by t-ishii66. All rights reserved.\n");
	printk("\n");

	idt_init();
	pic_init();
	pit_init();
	irq_unmask(0);			/* PIT */

	/* Temporary until tasks exist: enable interrupts here and show   */
	/* the tick counter once a second.  (From step 4 on, interrupts   */
	/* are enabled by the iret that starts the first task instead.)   */
	__asm__ volatile ("sti");
	for (;;) {
		__asm__ volatile ("hlt");	/* sleep until the next IRQ */
		if (timer_ticks / HZ != last_second) {
			last_second = timer_ticks / HZ;
			printk("ticks=%d (%d s)\n", timer_ticks, last_second);
		}
	}
}

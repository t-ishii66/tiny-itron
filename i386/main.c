/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* main.c -- C entry point, called from start.s on each CPU              */
/*                                                                        */
/* Step 1 of the v0.1.0 rewrite: only the boot path and VGA output exist. */
/* Interrupts, tasks and the second CPU are added in later steps.         */

#include "video.h"

int
main(void)
{
	video_init();
	printk("TinyITRON/386 for PC/AT (SMP)\n");
	printk("Copyright (c) 2000-2026 by t-ishii66. All rights reserved.\n");
	printk("\n");

	/* Nothing else to run yet.  Interrupts are still disabled (cli in */
	/* start.s), so hlt stops this CPU for good.                       */
	for (;;)
		__asm__ volatile ("hlt");
}

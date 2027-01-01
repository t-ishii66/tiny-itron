/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* page.h -- paging (see page.c)                                          */

#ifndef _PAGE_H
#define _PAGE_H

void paging_init(void);		/* CPU 0, once */
void paging_enable(void);	/* each CPU */

#endif

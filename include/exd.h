/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* exd.h -- extended (non-ITRON) services for user tasks                   */
/*                                                                          */
/* A user task runs in ring 3 and cannot touch the VGA hardware setup or   */
/* the kernel's screen state, so screen output goes through system calls.  */

#ifndef _EXD_H
#define _EXD_H

#include "itron.h"

/* Write string s at (row, col) with VGA attribute attr. */
void print_at(int row, int col, const char *s, UB attr);

/* Write n in decimal, right-justified in width columns, at (row, col). */
void print_dec_at(int row, int col, UW n, int width, UB attr);

/* Clear the whole screen. */
void clear_screen(void);

/* Move the blinking hardware cursor to (row, col). */
void set_cursor(int row, int col);

/* Write count copies of character c at (row, col). */
void fill_at(int row, int col, int count, char c, UB attr);

/* Send keyboard characters to data queue dtqid (0: nowhere, the default). */
void set_key_dtq(ID dtqid);

#endif

/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* video.h -- VGA text mode output (kernel side)                           */

#ifndef _VIDEO_H
#define _VIDEO_H

void video_init(void);
void video_putc(char c);
void printk(const char *fmt, ...);

/* Direct writes at a fixed screen position, used by the extended system  */
/* calls (kernel/syscall.c).  They do not move the printk position.       */
void video_write_at(int row, int col, const char *s, unsigned char attr);
void video_set_cursor(int row, int col);
void video_fill_at(int row, int col, int count, char c, unsigned char attr);
void video_write_dec_at(int row, int col, unsigned long n, int width,
			unsigned char attr);

#endif

/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* video.h -- VGA text mode output (kernel side)                           */

#ifndef _VIDEO_H
#define _VIDEO_H

void video_init(void);
void video_putc(char c);
void printk(const char *fmt, ...);

#endif

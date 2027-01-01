/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* video.c -- VGA text mode output                                        */
/*                                                                        */
/* In VGA text mode the screen is an 80 x 25 array of 16-bit cells at     */
/* physical 0xB8000.  Each cell is                                        */
/*                                                                        */
/*     bits 0-7   character code (code page 437, ASCII for 0x20-0x7E)     */
/*     bits 8-15  attribute: background color << 4 | foreground color    */
/*                                                                        */
/* Writing a cell changes the screen immediately; no driver or mode       */
/* setup is needed because the BIOS already left the card in this mode.   */
/* Paging is off (and later an identity map), so the kernel can use the   */
/* physical address directly as a pointer.                                */

#include <stdarg.h>
#include "video.h"

#define VGA_TEXT	((volatile unsigned short *)0xb8000)
#define VGA_COLS	80
#define VGA_ROWS	25
#define ATTR_GREEN	0x02	/* black background, green text */

/* Position where the next printk character goes. */
static int cur_row;
static int cur_col;

/* video_init -- clear the screen and start printing at the top left.    */
void
video_init(void)
{
	int	i;

	for (i = 0; i < VGA_COLS * VGA_ROWS; i++)
		VGA_TEXT[i] = (ATTR_GREEN << 8) | ' ';
	cur_row = 0;
	cur_col = 0;
}

/* scroll_up -- move rows 1..24 up to rows 0..23 and blank row 24.       */
static void
scroll_up(void)
{
	int	i;

	for (i = 0; i < VGA_COLS * (VGA_ROWS - 1); i++)
		VGA_TEXT[i] = VGA_TEXT[i + VGA_COLS];
	for (i = 0; i < VGA_COLS; i++)
		VGA_TEXT[VGA_COLS * (VGA_ROWS - 1) + i] = (ATTR_GREEN << 8) | ' ';
}

/* video_putc -- print one character at the cursor and advance it.       */
/* '\n' moves to the start of the next line.  Past the last row the      */
/* whole screen scrolls up by one line.                                  */
void
video_putc(char c)
{
	if (c == '\n') {
		cur_col = 0;
		cur_row++;
	} else {
		VGA_TEXT[cur_row * VGA_COLS + cur_col] =
			(ATTR_GREEN << 8) | (unsigned char)c;
		cur_col++;
		if (cur_col == VGA_COLS) {
			cur_col = 0;
			cur_row++;
		}
	}
	if (cur_row == VGA_ROWS) {
		scroll_up();
		cur_row = VGA_ROWS - 1;
	}
}

/* put_number -- print n in the given base (10 or 16).                   */
/* Digits come out least significant first, so they are collected in    */
/* buf and printed in reverse.  32 bits need at most 10 decimal digits.  */
static void
put_number(unsigned long n, unsigned int base)
{
	char	buf[10];
	int	len = 0;

	do {
		buf[len] = "0123456789abcdef"[n % base];
		len++;
		n = n / base;
	} while (n != 0);

	while (len > 0) {
		len--;
		video_putc(buf[len]);
	}
}

/* printk -- minimal printf for the kernel.                              */
/* Supported conversions: %s %c %d %x and %% (no width or flags).        */
void
printk(const char *fmt, ...)
{
	va_list		ap;
	const char	*s;
	long		d;

	va_start(ap, fmt);
	for (; *fmt != '\0'; fmt++) {
		if (*fmt != '%') {
			video_putc(*fmt);
			continue;
		}
		fmt++;
		switch (*fmt) {
		case 's':
			for (s = va_arg(ap, const char *); *s != '\0'; s++)
				video_putc(*s);
			break;
		case 'c':
			video_putc((char)va_arg(ap, int));
			break;
		case 'd':
			d = va_arg(ap, long);
			if (d < 0) {
				video_putc('-');
				d = -d;
			}
			put_number((unsigned long)d, 10);
			break;
		case 'x':
			put_number(va_arg(ap, unsigned long), 16);
			break;
		default:		/* "%%" and unknown conversions */
			video_putc(*fmt);
			break;
		}
	}
	va_end(ap);
}

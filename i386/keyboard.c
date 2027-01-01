/* Copyright (c) 2000 by t-ishii66. All rights reserved. ---------------*/
/* keyboard.c -- PS/2 keyboard: scan code -> character -> data queue      */
/*                                                                        */
/*   key ──▶ keyboard controller ──IRQ 1──▶ PIC ──vector 0x81──▶ CPU 0    */
/*   intr_irq1 (intr.s) ──▶ c_intr_irq1 (interrupt.c) ──▶ key_intr()      */
/*   ──▶ ipsnd_dtq(key_dtq_id, character) ──▶ the keyboard task's rcv_dtq */
/*                                                                        */
/* The controller sends a "scan code" for every key press and release    */
/* (BIOS default: scan code set 1, translated).  A release is the press   */
/* code with bit 7 set.  Only the keys of the main block are translated;  */
/* function keys, cursor keys and the like are ignored.                  */

#include "../kernel/kernel.h"
#include "x86.h"
#include "video.h"

#define KBD_DATA	0x60	/* scan code from the keyboard */
#define KBD_COMMAND	0x64	/* keyboard controller command port */
#define KBD_RESET_CPU	0xfe	/* controller command: pulse the CPU reset line */

#define SC_RELEASE	0x80	/* bit 7 of a scan code: key released */
#define SC_LSHIFT	0x2a
#define SC_RSHIFT	0x36
#define SC_CTRL		0x1d
#define SC_C		0x2e

/* Characters for scan codes 0x00-0x39, without and with Shift.          */
/* 0 = no character.  Enter gives '\r', Backspace '\b'.                  */
#define NUM_SCAN_CODES	0x3a

static const char normal_map[NUM_SCAN_CODES] = {
	0,    0x1b, '1', '2', '3', '4', '5', '6',	/* 0x00 Esc 1..6 */
	'7',  '8',  '9', '0', '-', '=', '\b', '\t',	/* 0x08 */
	'q',  'w',  'e', 'r', 't', 'y', 'u', 'i',	/* 0x10 */
	'o',  'p',  '[', ']', '\r', 0,  'a', 's',	/* 0x18 Enter Ctrl */
	'd',  'f',  'g', 'h', 'j', 'k', 'l', ';',	/* 0x20 */
	'\'', '`',  0,   '\\', 'z', 'x', 'c', 'v',	/* 0x28 LShift */
	'b',  'n',  'm', ',', '.', '/', 0,   '*',	/* 0x30 RShift */
	0,    ' '					/* 0x38 Alt Space */
};

static const char shift_map[NUM_SCAN_CODES] = {
	0,    0x1b, '!', '@', '#', '$', '%', '^',
	'&',  '*',  '(', ')', '_', '+', '\b', '\t',
	'Q',  'W',  'E', 'R', 'T', 'Y', 'U', 'I',
	'O',  'P',  '{', '}', '\r', 0,  'A', 'S',
	'D',  'F',  'G', 'H', 'J', 'K', 'L', ':',
	'"',  '~',  0,   '|', 'Z', 'X', 'C', 'V',
	'B',  'N',  'M', '<', '>', '?', 0,   '*',
	0,    ' '
};

static int	shift_down;
static int	ctrl_down;

/* Where key_intr() sends characters; set by the keyboard task with the */
/* extended service set_key_dtq().  0 = nowhere (keys are dropped).     */
ID	key_dtq_id;

/* key_intr -- handle one IRQ 1: read the scan code and act on it. */
void
key_intr(void)
{
	unsigned char	code = inb(KBD_DATA);
	unsigned char	key = code & ~SC_RELEASE;
	int		pressed = !(code & SC_RELEASE);
	char		c;

	if (key == SC_LSHIFT || key == SC_RSHIFT) {
		shift_down = pressed;
		return;
	}
	if (key == SC_CTRL) {
		ctrl_down = pressed;
		return;
	}
	if (!pressed || key >= NUM_SCAN_CODES)
		return;

	/* Ctrl+C: reset the machine.  run.sh starts QEMU with -no-reboot, */
	/* so QEMU exits instead of rebooting.                             */
	if (ctrl_down && key == SC_C) {
		video_write_at(12, 28, "  System halted.  ", 0x4f);
		outb(KBD_COMMAND, KBD_RESET_CPU);
		for (;;)
			;
	}

	if (shift_down)
		c = shift_map[key];
	else
		c = normal_map[key];
	if (c != 0 && key_dtq_id != 0)
		sys_ipsnd_dtq(key_dtq_id, c);	/* a full queue drops the key */
}

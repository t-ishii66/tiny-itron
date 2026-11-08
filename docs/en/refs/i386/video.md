# video.c / video.s / video.h / videoP.h

Target files: `i386/video.c`, `i386/video.s`, `i386/video.h`, `i386/videoP.h`

## Overview

The VGA text mode driver. It operates the 6845 CRT controller-compatible VGA text mode (80x25), and displays and scrolls kernel messages. It consists of the following files:

- **video.c**: the C implementation of the VGA driver. Provides `printk` (kernel printf), character output, scrolling, and direct VGA write functions
- **video.s**: the GCC compilation output of `video.c` (not hand-written assembly). Kept as a legacy file
- **video.h**: the public header. Prototype declarations of the externally callable functions
- **videoP.h**: the private header. Definitions of VGA constants, static variables, prototypes of internal functions, and custom va_list macros

## Constants and Macros

### videoP.h: VGA Constants

| Name | Value | Description |
|------|------|------|
| `G_BASE` | `0xB8000` | Linear address of VGA text mode (start of video memory) |
| `G_WIDTH` | `80 * 2` (= 160) | Number of bytes per line (80 characters x 2 bytes/character) |
| `G_HEIGHT` | `26` | Number of screen lines (26 lines are used as a buffer for scrolling) |
| `G_TOTAL` | `G_WIDTH * G_HEIGHT` (= 4160) | Number of bytes for the whole screen |
| `G_VID_ORG` | `12` | 6845 register number: display start address (Start Address High/Low, registers 12-13) |
| `G_CURSOR` | `14` | 6845 register number: cursor position (Cursor Location High/Low, registers 14-15) |
| `G_ATTR` | `0x02` | Character attribute: green text + black background (foreground: green = bit 1, background: black = 0) |

### io.h: I/O Port Constants (Related)

| Name | Value | Description |
|------|------|------|
| `IO_6845` | `0x3D4` | Index register of the 6845 CRT controller |
| `IO_6845_V` | `0x3DA` | Input status register 1 (for detecting vertical retrace) |

### videoP.h: Custom Variadic Argument Macros

```c
typedef char*  va_list;
#define va_start(ap, param)   (ap = (char*)&param + sizeof(param))
#define va_start2(ap, param)  (ap = (char*)param + sizeof(param))
#define va_arg(ap, type)      ((type*)(ap += sizeof(type)))[-1]
#define va_end(ap)
```

**Summary:** Instead of using the standard library's `<stdarg.h>`, it defines its own variadic argument macros. Because the standard library is not available in a freestanding environment (an OS kernel), it uses its own implementation based on the layout of arguments on the stack.

| Macro | Description |
|--------|------|
| `va_start(ap, param)` | Sets `ap` to the address of the argument following `param`. Computed from the address `&param` |
| `va_start2(ap, param)` | A variant of `va_start` for when `param` is a pointer. Uses the value of the pointer itself as the base address. Used by `printk2` |
| `va_arg(ap, type)` | Advances `ap` by `sizeof(type)` bytes and returns the value of type `type` at the previous position |
| `va_end(ap)` | Empty macro (does nothing) |

## Structures and Types

Defined in videoP.h:

```c
typedef char*  va_list;
```

The pointer type for variadic arguments. Used to read the arguments on the stack sequentially.

## Global Variables

### video_lk (video.c)

```c
static unsigned long video_lk = 0;
```

**Summary:** The spinlock variable for video output. Used for mutual exclusion in `printk` and `printk2`. Prevents simultaneous output from multiple CPUs in the SMP environment.

**Initial value:** 0 (unlocked state)

**Where used:** At the start of `printk()` and `printk2()`, it locks with `smp_lock(&video_lk)`, and at the end it unlocks with `smp_unlock(&video_lk)`.

### c_x (videoP.h)

```c
static unsigned short c_x;
```

**Summary:** The current cursor X coordinate (column number, 0-79).

### c_y (videoP.h)

```c
static unsigned short c_y;
```

**Summary:** The current cursor Y coordinate (row number, 0-24).

### c_y_max (videoP.h)

```c
static unsigned short c_y_max;
```

**Summary:** The maximum value of the current Y coordinate. Initialized to 24 by `video_init()`. Incremented on scrolling.

### scrolltop (videoP.h)

```c
static unsigned short scrolltop;
```

**Summary:** The scroll offset. The value set in the 6845's display start address register. Scrolling by one line adds 80 (80 characters/line). When `scrolltop` exceeds `80 * 25`, it wraps around to the start of VGA memory.

## Function Reference

### video_init

```c
void video_init(void);
```

**Summary:** Initializes the video driver. Resets the cursor position and sets the 6845's display start address.

**Arguments:** None

**Return value:** None

**Processing:**

1. Set `c_x` and `c_y` to 0 (move the cursor to the top left)
2. Set `c_y_max` to 24
3. Set `scrolltop` to 0
4. Reset the 6845's display start address to 0 with `video_set_6845(G_VID_ORG, 0)`

**Caller:** Kernel initialization (`all_init()` in `main()`)

### printk

```c
void printk(char *s, ...);
```

**Summary:** The kernel printf function. Takes a format string and variadic arguments and outputs to VGA text mode. With mutual exclusion via a spinlock.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `s` | `char *` | Format string |
| `...` | Variadic | Arguments corresponding to the format specifiers |

**Return value:** None

**Processing:**

1. Acquire the spinlock with `smp_lock(&video_lk)`
2. Process the format string one character at a time:
   - `%s`: get a `char*` with `va_arg` and output the string with `video_puts`
   - `%x`: get a `long` with `va_arg` and output in hexadecimal with `video_putn(n, 16)`
   - `%d`: get a `long` with `va_arg` and output in decimal with `video_putn(n, 10)`
   - `%c`: get a `long` with `va_arg` and output one character with `video_putc`
   - Any other character after `%`: output `%` and the next character as-is
   - Characters other than `%`: output as-is with `video_putc`
3. Release the spinlock with `smp_unlock(&video_lk)`

**Callers:** Throughout the kernel (debug output, initialization messages, error output, etc.)

**Notes:**

- **It must not be called from user processes**. Because there are I/O operations when scrolling, calling it in Ring 3 is not safe
- Only the `%s`, `%x`, `%d`, `%c` format specifiers are supported. `%p`, `%u`, `%ld`, etc. are not supported
- Decimal display of negative integers is not supported (they are treated as unsigned integers)

### printk2

```c
void printk2(char **sp);
```

**Summary:** A variant of printk for the system call handler. Receives the pointer to the format string via a pointer.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `sp` | `char **` | A pointer to a pointer to the format string. `*sp` points to the format string |

**Return value:** None

**Processing:**

1. Get the pointer to the format string from `*sp`
2. Set the start position of the variadic arguments with `va_start2(ap, sp)` (`va_start2` uses the value of `sp` as the base address)
3. From then on, perform the same format processing as `printk`
4. With mutual exclusion via a spinlock

**Caller:** The printk system call within `c_intr_syscall` (the system call handler)

**Notes:** Unlike `va_start`, the `va_start2` macro uses the value of `param` itself as the base address rather than the address of `param` (`&param`). This is because the system call arguments are pushed directly onto the stack.

### video_puts

```c
void video_puts(char *p);
```

**Summary:** Outputs a NULL-terminated string to the VGA.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `p` | `char *` | The NULL-terminated string to output |

**Return value:** None

**Processing:**

1. Call `video_putc` for each character of the string
2. If `c_y == 20`, additionally output '#' after each character (for debugging, scroll region detection)
3. Finish when the NULL character is reached

**Callers:** `printk`, `printk2`, `video_putn`

**Notes:** The `c_y == 20` check is leftover debugging code that additionally outputs the value of the static variable `c` ('#').

### video_putc

```c
void video_putc(char c);
```

**Summary:** Outputs one character to VGA text mode. Automatically handles newlines, line-end wrapping, and screen scrolling.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `c` | `char` | The character to output |

**Return value:** None

**Processing:**

1. Compute the address of the output position: `G_BASE + 2 * scrolltop + c_y * 160 + c_x * 2`
2. If the character is `'\n'`:
   - Increment `c_y` and reset `c_x` to 0
3. Otherwise:
   - Call `video_wait()` (currently an empty implementation)
   - Write the character code (even byte)
   - Write the attribute byte `G_ATTR` (0x02: green) (odd byte)
   - Increment `c_x`
   - If `c_x` becomes 80 or more, reset `c_x` to 0 and increment `c_y`
4. If `c_y` exceeds 24, call `video_scroll()` to scroll the screen, and set `c_y` to 24

**Callers:** `video_puts`, `printk`, `printk2`

### video_putn

```c
void video_putn(unsigned int n, int mode);
```

**Summary:** Converts a number to a string and outputs it to the VGA. Supports hexadecimal and decimal.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `n` | `unsigned int` | The number to output (unsigned) |
| `mode` | `int` | Output mode: 16 = hexadecimal, 10 = decimal |

**Return value:** None

**Processing:**

1. If `n == 0`, output "0" and finish
2. If `mode == 16`:
   - Convert to hexadecimal characters 2 digits at a time, starting from the lowest byte
   - Insert the converted characters at the front to maintain reverse order
   - Output with `video_puts`
3. If `mode == 10`:
   - Convert to decimal characters starting from the lowest digit with `n % 10`
   - Insert the converted characters at the front to maintain reverse order
   - Output with `video_puts`

**Callers:** `printk`, `printk2` (format specifiers `%x`, `%d`)

**Notes:**

- Hexadecimal output uses lowercase (`a`-`f`)
- The buffer size is 64 bytes (with plenty of margin)
- Because hexadecimal output is processed per byte (2 digits at a time), unnecessary upper zero bytes are not output (e.g. 0x00FF is "ff")

### video_set_6845

```c
static void video_set_6845(unsigned short reg, unsigned short val);
```

**Summary:** Writes a 16-bit value to a 6845 CRT controller register.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `reg` | `unsigned short` | Register number (for the high byte). Writes to the two registers `reg` and `reg+1` |
| `val` | `unsigned short` | The 16-bit value to write |

**Return value:** None

**Processing:**

1. Wait for vertical retrace with `video_wait()` (currently an empty implementation)
2. Write the register number `reg` to `IO_6845` (0x3D4)
3. Write the upper byte of `val` to `IO_6845 + 1` (0x3D5)
4. Write the register number `reg + 1` to `IO_6845`
5. Write the lower byte of `val` to `IO_6845 + 1`

**Callers:** `video_init`, `video_scroll`, `video_cursor`, `vga_clear`

### video_scroll

```c
static void video_scroll(void);
```

**Summary:** Scrolls the screen up by one line.

**Arguments:** None

**Return value:** None

**Processing:**

1. Add 80 to `scrolltop` (80 characters/line)
2. Increment `c_y_max`
3. Update the 6845's display start address with `video_set_6845(G_VID_ORG, scrolltop)` (hardware scrolling)
4. Clear the new bottom line with `video_clear_line()`
5. If `scrolltop > 80 * 25` (= 2000) (when the scrollable range of VGA memory has been exceeded):
   - Copy data from the lower part of VGA memory to the start (`video_copy`)
   - Reset the cursor position and scroll offset
   - Clear the bottom line again with `video_clear_line()`

**Caller:** `video_putc` (when `c_y > 24`)

**Notes:** Hardware scrolling is fast because it only changes the 6845's display start address, but wraparound handling is needed due to the limited size of VGA memory.

### video_clear_line

```c
static void video_clear_line(void);
```

**Summary:** Clears the current line (c_y) with NUL characters.

**Arguments:** None

**Return value:** None

**Processing:**

1. Compute the address from the current cursor position (`c_y`, `c_x`, `scrolltop`)
2. Fill 160 bytes (80 characters x 2 bytes) with 0x00

**Caller:** `video_scroll`

### video_cursor

```c
static void video_cursor(void);
```

**Summary:** Updates the 6845's hardware cursor position.

**Arguments:** None

**Return value:** None

**Processing:**

1. Compute the cursor position: `c_y * 160 + c_x`
2. Set it in the 6845's cursor register with `video_set_6845(G_CURSOR, c)`

**Caller:** (not called in the current code)

**Notes:** It is defined, but because it is not explicitly called from `video_putc` or elsewhere, the hardware cursor is not updated.

### video_copy

```c
static void video_copy(unsigned long src, unsigned long dst, unsigned short len);
```

**Summary:** Performs a byte copy between memory locations.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `src` | `unsigned long` | Linear address of the copy source |
| `dst` | `unsigned long` | Linear address of the copy destination |
| `len` | `unsigned short` | Number of bytes to copy |

**Return value:** None

**Processing:** Copies `len` bytes from `src` to `dst`, one byte at a time.

**Caller:** `video_scroll` (on VGA memory wraparound)

### video_wait

```c
static void video_wait(void);
```

**Summary:** A function that waits for the vertical retrace period. Currently an empty implementation.

**Arguments:** None

**Return value:** None

**Processing:** Does nothing (the commented-out implementation polled the status register at `IO_6845_V` (0x3DA) to wait for vertical retrace).

**Callers:** `video_putc`, `video_set_6845`, `video_scroll`

**Notes:** Because it is an empty implementation, screen tearing may occur, but this is not a problem on QEMU.

### vga_clear

```c
void vga_clear(void);
```

**Summary:** Clears the entire VGA text screen (direct VGA memory write).

**Arguments:** None

**Return value:** None

**Processing:**

1. Write `0x0700 | ' '` (gray background + space) to 80x25 characters (= 2000 words) from the start of VGA memory (0xB8000)
2. Reset `scrolltop` to 0
3. Reset `c_x` and `c_y` to 0

**Caller:** `draw_header()` (user task, Ring 3)

**Notes:**
- Unlike `G_ATTR` (0x02: green) used by `printk`'s scrolling, it initializes with `0x07` (gray).
- Previously it reset the display start address with `video_set_6845(G_VID_ORG, 0)`, but because `video_set_6845` uses `outb` (an I/O port instruction), calling it from Ring 3 (IOPL=0) raises a #GP exception. Since the display start address has already been set to 0 in `video_init` (Ring 0), it is omitted here.

### vga_write_at

```c
void vga_write_at(int row, int col, char *s, unsigned char attr);
```

**Summary:** Writes a string directly at the specified row and column. Used for fixed-position display that does not need scrolling.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `row` | `int` | Display row number (0-24) |
| `col` | `int` | Display column number (0-79) |
| `s` | `char *` | The NULL-terminated string to output |
| `attr` | `unsigned char` | Character attribute byte |

**Return value:** None

**Processing:**

1. Compute the address of the specified position in VGA memory: `G_BASE + row * 80 + col` (in words)
2. For each character of the string, write a word combining the character code and attribute byte (`attr << 8 | char`)
3. Finish when the column number reaches 80 or the NULL character is reached

**Callers:** User tasks (status display, etc.)

**Notes:** Because it is a direct write that does not take the scroll offset (`scrolltop`) into account, the display position may shift after scrolling has occurred. It can also be safely called from Ring 3 (user mode).

### vga_write_dec_at

```c
void vga_write_dec_at(int row, int col, unsigned long n, int width, unsigned char attr);
```

**Summary:** Displays an unsigned integer in decimal, right-aligned, at the specified row and column.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `row` | `int` | Display row number (0-24) |
| `col` | `int` | Display start column number (0-79) |
| `n` | `unsigned long` | The number to output |
| `width` | `int` | Display width (right-aligned; padding is filled with spaces) |
| `attr` | `unsigned char` | Character attribute byte |

**Return value:** None

**Processing:**

1. Convert the number to a decimal string (stored in `buf[12]` in little-endian order, then reversed)
2. Left-pad with spaces by `width` minus the number of digits
3. Write directly to VGA memory

**Callers:** User tasks (status display of counter values, etc.)

**Notes:** Like `vga_write_at`, it is a direct write that does not take `scrolltop` into account. It can display numbers of up to 11 digits (a constraint of the buffer size).

## About video.s

`video.s` is the assembly output generated by compiling `video.c` with GCC. It is not hand-written assembly; the GCC compilation result is included as-is in the source tree. The comment at the top of the file:

```asm
.file  "video.c"
.version  "01.01"
gcc2_compiled.:
```

This indicates that it was generated by a GCC 2.x compiler. In the current build, `video.c` is compiled directly, so `video.s` is not referenced.

## Supplementary Notes

### VGA Text Mode Memory Layout

In VGA text mode, one character is represented by 2 bytes (a word):

```
Address    Contents
0xB8000    character code (char 0,0)
0xB8001    attribute byte (char 0,0)
0xB8002    character code (char 0,1)
0xB8003    attribute byte (char 0,1)
...
0xB80A0    character code (char 1,0)  (= 0xB8000 + 160)
```

Structure of the attribute byte:

```
Bit 7:      blink (B)
Bits 6-4:   background color (RGB)
Bit 3:      high intensity (I)
Bits 2-0:   foreground color (RGB)
```

`G_ATTR = 0x02` means "black background + green foreground".

### How Scrolling Works

This driver uses hardware scrolling:

1. By shifting the 6845's display start address (`G_VID_ORG`) by 80 characters, it changes the position from which VGA memory is read out
2. VGA memory is used for `G_HEIGHT` (26 lines)
3. When `scrolltop` exceeds `80 * 25` (2000), it copies data from the back of VGA memory to the start to wrap around
4. Compared with software scrolling (copying the whole screen), hardware scrolling is fast, but wraparound handling is required

### Mutual Exclusion via Spinlock

`printk` and `printk2` acquire the spinlock with `smp_lock(&video_lk)` / `smp_unlock(&video_lk)`. As a result, even if CPU 0 and CPU 1 output to the screen simultaneously in the SMP environment, garbled characters and inconsistent cursor positions do not occur.

### Usage Restrictions on printk

`printk` is for kernel mode (Ring 0) only. For screen output from user tasks, use the following alternatives:

- `printk2` via a system call (ISR context)
- `vga_write_at` / `vga_write_dec_at` (direct VGA writes, Ring 3 safe)

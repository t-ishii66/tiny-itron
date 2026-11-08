# lib_exd.c

Target file: `lib/lib_exd.c`

## Overview

A file that provides the user library wrappers for the non-ITRON extension system calls. It defines APIs for calling, from user tasks, hardware-dependent features that are not included in the ITRON v4.0.0 specification, such as VGA text output, keyboard input, and stack allocation.

Each function calls the kernel handler (`kernel/sys_exd.c`) through `syscall()` with the corresponding `TFN_EXD_*` function code. The sign-inverted value of the function code is passed as the first argument of `syscall()` (the same convention as the ITRON wrappers).

## Function Reference

### VGA Output

#### print_at

```c
void print_at(int row, int col, char *s, unsigned char attr);
```

**Overview:** Displays a string at the specified position on the VGA screen.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `row` | `int` | Row number (0 to 24) |
| `col` | `int` | Column number (0 to 79) |
| `s` | `char *` | String to output |
| `attr` | `unsigned char` | VGA color attribute (e.g. 0x0F=white, 0x0A=green) |

**Return value:** None (void)

**Processing:** Calls `syscall(-TFN_EXD_VGA_WRITE, row, col, s, attr)`. On the kernel side, `sys_vga_write_at()` → `vga_write_at()` is executed.

**Notes:** Allows safe VGA output from Ring 3 (user mode). Unlike `printk()`, it does not scroll.

---

#### print_dec_at

```c
void print_dec_at(int row, int col, unsigned long n, int width,
        unsigned char attr);
```

**Overview:** Displays an unsigned integer in decimal at the specified position on the VGA screen.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `row` | `int` | Row number (0 to 24) |
| `col` | `int` | Column number (0 to 79) |
| `n` | `unsigned long` | Number to output |
| `width` | `int` | Number of display digits (right-aligned) |
| `attr` | `unsigned char` | VGA color attribute |

**Return value:** None (void)

**Processing:** Calls `syscall(-TFN_EXD_VGA_DEC, row, col, n, width, attr)`. On the kernel side, `sys_vga_write_dec_at()` → `vga_write_dec_at()` is executed.

---

#### clear_screen

```c
void clear_screen(void);
```

**Overview:** Clears the entire VGA screen.

**Arguments:** None

**Return value:** None (void)

**Processing:** Calls `syscall(-TFN_EXD_VGA_CLEAR)`. On the kernel side, `sys_vga_clear()` → `vga_clear()` is executed.

---

#### fill_at

```c
void fill_at(int row, int col, int len, int ch, unsigned char attr);
```

**Overview:** Fills the specified length with the specified character, starting at the specified position on the VGA screen.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `row` | `int` | Row number (0 to 24) |
| `col` | `int` | Starting column number (0 to 79) |
| `len` | `int` | Number of characters to fill |
| `ch` | `int` | Character code to fill with |
| `attr` | `unsigned char` | VGA color attribute |

**Return value:** None (void)

**Processing:** Calls `syscall(-TFN_EXD_VGA_FILL, row, col, len, ch, attr)`. On the kernel side, `sys_vga_fill_at()` writes directly to VGA memory. It is clipped at the end of the line (column 79).

---

### Keyboard Input

#### key_read (deprecated)

```c
int key_read(void);
```

**Overview:** Deprecated. Keyboard input has been migrated to DTQ (`rcv_dtq`). Calling it returns `E_NOSPT`.

---

#### set_key_task

```c
void set_key_task(int id);
```

**Overview:** Sets the ID of the DTQ that the keyboard ISR sends to with `ipsnd_dtq`.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `id` | `int` | Destination DTQ ID for keyboard input |

**Return value:** None (void)

**Processing:** Calls `syscall(-TFN_EXD_KEY_SETTASK, id)`. On the kernel side, `sys_key_set_task()` sets the global variable `key_dtq_id`.

**Usage example:** `kbd_task` (Task 4) calls `set_key_task(2)` during initialization, configuring the keyboard ISR to send characters to DTQ 2.

---

### Memory Management

#### tsk_stack_alloc

```c
VP tsk_stack_alloc(int size);
```

**Overview:** Allocates memory from the kernel's stack pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `size` | `int` | Allocation size (bytes) |

**Return value:** `VP` -- Start address of the allocated memory block. `NULL` on failure.

**Processing:** Calls `syscall(-TFN_EXD_STACK_ALLOC, size)`. On the kernel side, `sys_stack_alloc_sc()` → `stack_alloc()` is executed. The return value is cast to `VP` (void pointer) and returned.

**Usage example:** When a user task creates a new task with `cre_tsk`, it specifies the area allocated by this function in `T_CTSK.stk`.

## Notes

- 7 functions in total. They use the same `syscall()` trap mechanism as the ITRON standard API (`lib/lib_tsk.c`, etc.).
- The VGA output functions (`print_at`, `print_dec_at`, `clear_screen`, `fill_at`) provide a means of safely manipulating the screen from Ring 3. Because `printk()` internally calls `video_scroll()`, which includes `outb` (I/O port access), calling it from Ring 3 raises a #GP exception.
- `key_read` is deprecated. Keyboard input has been migrated to go via DTQ (`ipsnd_dtq`/`rcv_dtq`). `set_key_task` is used to register the DTQ ID.

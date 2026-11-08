# sys_exd.c

Target file: `kernel/sys_exd.c`

## Overview

This file provides the kernel-side handlers for non-ITRON extended system calls (extended syscalls). It exposes hardware-dependent functionality not included in the ITRON v4.0.0 specification — VGA text output, keyboard input, stack allocation, and so on — to user tasks via syscalls.

Every handler receives `W apic` (APIC ID) as its first argument. This is a calling convention automatically applied by the syscall dispatcher (`c_intr_syscall`), and the handlers themselves do not use it.

Dependent headers: `i386/video.h` (VGA functions), `i386/keyboard.h` (keyboard functions), `kernel/pool.h` (stack allocation)

## Function Reference

### VGA Output

#### sys_vga_write_at

```c
ER sys_vga_write_at(W apic, int row, int col, char *s, unsigned char attr);
```

**Summary:** Writes a string at the specified position in VGA text-mode memory.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |
| `row` | `int` | Row number (0–24) |
| `col` | `int` | Column number (0–79) |
| `s` | `char *` | String to output |
| `attr` | `unsigned char` | VGA color attribute (e.g. 0x0F=white, 0x0A=green) |

**Return value:** `ER` -- always `E_OK`

**Processing:** Calls `vga_write_at(row, col, s, attr)`. Writes directly to VGA text-mode memory (0xB8000). Does not scroll.

---

#### sys_vga_write_dec_at

```c
ER sys_vga_write_dec_at(W apic, int row, int col, unsigned long n,
        int width, unsigned char attr);
```

**Summary:** Writes an unsigned integer in decimal at the specified position in VGA text-mode memory.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |
| `row` | `int` | Row number (0–24) |
| `col` | `int` | Column number (0–79) |
| `n` | `unsigned long` | Number to output |
| `width` | `int` | Number of display digits (right-aligned) |
| `attr` | `unsigned char` | VGA color attribute |

**Return value:** `ER` -- always `E_OK`

**Processing:** Calls `vga_write_dec_at(row, col, n, width, attr)`.

---

#### sys_vga_clear

```c
ER sys_vga_clear(W apic);
```

**Summary:** Clears the entire VGA screen.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |

**Return value:** `ER` -- always `E_OK`

**Processing:** Calls `vga_clear()`. Fills VGA text-mode memory (80x25) with space characters.

---

#### sys_vga_fill_at

```c
ER sys_vga_fill_at(W apic, int row, int col, int len, int ch,
        unsigned char attr);
```

**Summary:** Fills a specified length with a specified character, starting from the specified position in VGA text-mode memory.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |
| `row` | `int` | Row number (0–24) |
| `col` | `int` | Starting column number (0–79) |
| `len` | `int` | Number of characters to fill |
| `ch` | `int` | Character code to fill with |
| `attr` | `unsigned char` | VGA color attribute |

**Return value:** `ER` -- always `E_OK`

**Processing:** Accesses VGA text-mode memory (0xB8000) directly, and overwrites `len` characters starting from position `row * 80 + col` with `(attr << 8) | ch`. It is clipped so as not to go past the end of the row (column 79).

**Caveats:** Unlike the other VGA functions, it does not call the functions in `video.h` but writes directly to VGA memory.

---

### Keyboard Input

#### sys_key_getc_sc

```c
ER sys_key_getc_sc(W apic);
```

**Summary:** Deprecated. Keyboard input has moved to DTQ (`ipsnd_dtq`/`rcv_dtq`).

**Return value:** `ER` -- always `E_NOSPT`

---

#### sys_key_set_task

```c
ER sys_key_set_task(W apic, int task_id);
```

**Summary:** Sets the ID of the DTQ to which the keyboard ISR sends via `ipsnd_dtq`.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |
| `task_id` | `int` | DTQ ID (the argument name remains `task_id` for historical reasons) |

**Return value:** `ER` -- always `E_OK`

**Processing:** Sets `task_id` into the global variable `key_dtq_id`. The keyboard ISR (`key_intr`) sends characters to this DTQ with `ipsnd_dtq(0, key_dtq_id, ch)`.

---

### Memory Management

#### sys_stack_alloc_sc

```c
ER sys_stack_alloc_sc(W apic, int size);
```

**Summary:** Allocates memory from the kernel's stack pool.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID (syscall convention, unused) |
| `size` | `int` | Allocation size (bytes) |

**Return value:** `ER` -- the address of the allocated memory (`VP` cast to `ER`). `NULL` (0) on failure.

**Processing:** Calls `stack_alloc((SIZE)size)`, casts the return value to `ER`, and returns it. `stack_alloc` allocates a memory block from the kernel's stack pool (`kernel/pool.c`).

**Caveats:** The return value is a pointer, not a normal `ER` error code. The caller must interpret the return value as a `VP` (void pointer). It is mainly used to reserve stack space when a user task creates a new task with `cre_tsk`.

## Notes

### syscall Calling Convention

The first argument `W apic` of every handler is something the syscall dispatcher (`c_intr_syscall` in `i386/syscall.c`) obtains from the interrupt frame as the APIC ID and passes automatically. None of the extended syscall handlers use it, but it is included in the argument list for uniform dispatch with the ITRON syscall handlers.

### Dual Use of the Return Value

`sys_key_getc_sc` and `sys_stack_alloc_sc` repurpose a return value that is nominally of type `ER` (error code) as a character code or a pointer. Because the user-side wrappers (`lib/lib_exd.c`) cast it to the appropriate type before returning, it appears type-safe to the user.

# exd.h

Target file: `include/exd.h`

## Overview

A header file that provides the prototype declarations of the non-ITRON extension user API. It defines the interface for user tasks to use hardware-dependent features not included in the ITRON v4.0.0 specification (VGA output, keyboard input, stack allocation).

The implementation is in `lib/lib_exd.c`, and each function calls the corresponding kernel handler (`kernel/sys_exd.c`) via `syscall()`.

Dependent header: `itron.h` (for the definition of the VP type)

## Include Guard

```c
#ifndef _EXD_H
#define _EXD_H
```

## Function Prototypes

### VGA Output

| Prototype | Description |
|-------------|------|
| `void print_at(int row, int col, char *s, unsigned char attr)` | Display a string at the specified position |
| `void print_dec_at(int row, int col, unsigned long n, int width, unsigned char attr)` | Display a decimal number at the specified position |
| `void clear_screen(void)` | Clear the entire screen |
| `void fill_at(int row, int col, int len, int ch, unsigned char attr)` | Fill the specified position with the specified character |

### Keyboard Input

| Prototype | Description |
|-------------|------|
| `int key_read(void)` | Deprecated (returns E_NOSPT; migrated to DTQ) |
| `void set_key_task(int id)` | Set the destination DTQ ID for the keyboard ISR |

### Memory Management

| Prototype | Description |
|-------------|------|
| `VP tsk_stack_alloc(int size)` | Allocate memory from the stack pool |

## Naming Conventions

ITRON standard syscalls and non-ITRON extension syscalls differ in how function names correspond and in their TFN code scheme.

### ITRON Standard syscalls

The user function name and the kernel handler name correspond by the presence or absence of the `sys_` prefix.

```
User: cre_tsk()  →  Kernel: sys_cre_tsk()
User: slp_tsk()  →  Kernel: sys_slp_tsk()
User: sig_sem()  →  Kernel: sys_sig_sem()
```

### Non-ITRON Extension syscalls

The user function name and the kernel handler name use different naming schemes. The user side uses concise English names, and the kernel side uses names that reflect the hardware feature.

```
User: print_at()     →  Kernel: sys_vga_write_at()
User: print_dec_at() →  Kernel: sys_vga_write_dec_at()
User: clear_screen() →  Kernel: sys_vga_clear()
User: fill_at()      →  Kernel: sys_vga_fill_at()
User: key_read()     →  Kernel: sys_key_getc_sc()  (deprecated)
User: set_key_task() →  Kernel: sys_key_set_task()  (registers the DTQ ID)
User: tsk_stack_alloc()  →  Kernel: sys_stack_alloc_sc()
```

### TFN Code Scheme

Function codes (TFN) are defined in `include/itron.h`. The number ranges are separated between ITRON standard and non-ITRON extensions.

| Category | TFN range | Example |
|------|---------|-----|
| ITRON standard | -0x05 to -0xcd | `TFN_CRE_TSK` (-0x05), `TFN_ACRE_ISR` (-0xcd) |
| Non-ITRON extension (legacy) | -0xe1 to -0xe2 | `TFN_EXD_PRINT` (-0xe1), `TFN_EXD_TCPIP` (-0xe2) |
| Non-ITRON extension (new) | -0xe3 to -0xe9 | `TFN_EXD_VGA_WRITE` (-0xe3) to `TFN_EXD_STACK_ALLOC` (-0xe9) |

Concrete TFN constants (from `itron.h`):

| Constant | Value | Corresponding kernel handler |
|------|-----|---------------------|
| `TFN_EXD_VGA_WRITE` | -0xe3 | `sys_vga_write_at` |
| `TFN_EXD_VGA_DEC` | -0xe4 | `sys_vga_write_dec_at` |
| `TFN_EXD_VGA_CLEAR` | -0xe5 | `sys_vga_clear` |
| `TFN_EXD_VGA_FILL` | -0xe6 | `sys_vga_fill_at` |
| `TFN_EXD_KEY_GETC` | -0xe7 | `sys_key_getc_sc` |
| `TFN_EXD_KEY_SETTASK` | -0xe8 | `sys_key_set_task` |
| `TFN_EXD_STACK_ALLOC` | -0xe9 | `sys_stack_alloc_sc` |

## Notes

- `exd.h` is included from the user task source (`kernel/user.c`).
- Because it includes `itron.h` internally, types such as `VP` and `ER` automatically become available.
- The prototypes of the ITRON standard API are declared in `itron.h` itself; `exd.h` is responsible only for the non-ITRON extension API.

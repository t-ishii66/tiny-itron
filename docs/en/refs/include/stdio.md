# include/stdio.h - Memory Management Structures and printk Declaration

## Overview

Defines the data structures for in-kernel memory management and the declaration of the kernel printf function (`printk`).
It does `#include` of `itron.h` and uses the basic ITRON types.

## Constants

### Memory Allocation

| Constant | Value | Description |
|------|------------|------|
| `ALLOCATION_SIZE` | `4096` | Number of entries in the allocation management table |
| `MEM_FLAG_ALLOC` | `0x01` | Allocated flag |
| `MEM_FLAG_FREE` | `0x00` | Unused flag |
| `MEM_ALIGN` | `0xfffff000` | 4K page alignment mask |

`MEM_ALIGN` aligns an address to a 4KB (4096-byte) boundary by masking off the lower 12 bits.
By doing `addr & MEM_ALIGN`, you can obtain the start of the 4K page containing the address.

## Structures

### allocation_t - Memory Allocation Management Entry

```c
typedef struct allocation {
    B       flag;       /* Allocation flag */
    VP      base;       /* Start address of the memory block */
    UW      size;       /* Size of the memory block */
} allocation_t;
```

| Field | Type | Description |
|------------|------|------|
| `flag` | `B` | Allocation state (`MEM_FLAG_ALLOC`=allocated, `MEM_FLAG_FREE`=unused) |
| `base` | `VP` | Start address of the memory block |
| `size` | `UW` | Size of the memory block (bytes) |

A management table made up of at most `ALLOCATION_SIZE` (4096) entries, which tracks the memory allocation state within the kernel.

## Functions

### printk - Kernel printf

```c
void printk(char*, ...);
```

A `printf`-equivalent function usable in kernel space.
It takes variable arguments and outputs a formatted string to the VGA text mode screen.

From user tasks, `printk` is called via a syscall using the `TFN_EXD_PRINT` function code (the `printf` wrapper in the lib layer).

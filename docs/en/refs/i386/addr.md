# addr.md

Target file: `i386/addr.h`

## Overview

Constant definitions for the memory address map and segment selectors. Defines the kernel's linear address layout, GDT selector values, per-CPU stack pointers, memory pool ranges, and the FDC buffer address.

This kernel adopts a flat memory model (base address 0), while managing the segments for the 16-bit boot code and the 32-bit kernel/user code in the GDT.

## Constants and Macros

### Linear Addresses

| Constant | Value | Description |
|------|------|------|
| `AL_BOOT` | `0x7c00` | Load address of the BIOS boot loader |
| `AL_KERNEL16` | `0x3000` | Start address of the 16-bit kernel code. Placed on a 4KB page boundary |
| `AL_KERNEL32` | `0x0` | Base address of the 32-bit kernel code (flat model) |
| `AL_USER32` | `0x0` | Base address of the 32-bit user code (flat model, shared with the kernel) |
| `AL_GDT` | `0x2000` | Placement address of the GDT (Global Descriptor Table) |
| `AL_IDT` | `0x2100` | Placement address of the IDT (Interrupt Descriptor Table) |
| `AL_MAX` | `0x500000` | Upper limit of usable memory (5MB) |

### Segment Offset Addresses

| Constant | Value | Description |
|------|------|------|
| `AS_GDT` | `0` | Segment offset of the GDT (relative to 16-bit mode) |
| `AS_IDT` | `0` | Segment offset of the IDT (relative to 16-bit mode) |

### Segment Selectors

#### 16-bit Kernel Segments

| Constant | Value | RPL | Description |
|------|------|-----|------|
| `SEL_K16_C` | `0x08` | 0 | 16-bit kernel code segment |
| `SEL_K16_D` | `0x10` | 0 | 16-bit kernel data segment |
| `SEL_K16_S` | `0x18` | 0 | 16-bit kernel stack segment |

#### 32-bit Kernel Segments (Ring 0)

| Constant | Value | RPL | Description |
|------|------|-----|------|
| `SEL_K32_C` | `0x20` | 0 | 32-bit kernel code segment. CS=0x20 |
| `SEL_K32_D` | `0x28` | 0 | 32-bit kernel data segment. DS=0x28 |
| `SEL_K32_S` | `0x30` | 0 | 32-bit kernel stack segment. SS=0x30 |

#### TSS (Task State Segment) Selectors

| Constant | Value | Description |
|------|------|------|
| `SEL_TSS0` | `0x38` | TSS selector for CPU 0. Loaded into the Task Register with `ltr`; task switching is achieved by dynamically updating TSS.esp0 |
| `SEL_TSS1` | `0x40` | TSS selector for CPU 1. Same `ltr` + dynamic TSS.esp0 update scheme as CPU 0 |

#### 32-bit User Segments (Ring 3)

| Constant | Value | RPL | Description |
|------|------|-----|------|
| `SEL_U32_C` | `0x58` | 3 | 32-bit user code segment. CS=0x5B (0x58 | RPL 3) |
| `SEL_U32_D` | `0x60` | 3 | 32-bit user data segment. DS=0x63 (0x60 \| RPL 3) |
| `SEL_U32_S` | `0x68` | 3 | 32-bit user stack segment. SS=0x6B (0x68 | RPL 3) |

#### System Call Gate

| Constant | Value | Description |
|------|------|------|
| `SEL_SYSCALL` | `0x70` | Call gate selector for system calls |

### CPU 0 Stack Pointers

| Constant | Value | Description |
|------|------|------|
| `CPU0_SP` | `0x7a0000` | Initial stack pointer for CPU 0 (at Ring 0 startup) |
| `CPU0_SP0` | `0x790000` | Ring 0 stack pointer for CPU 0 (set in the TSS SP0) |
| `CPU0_SP3` | `0x780000` | Ring 3 stack pointer for CPU 0 (corresponds to the TSS SP3) |

### CPU 1 Stack Pointers

| Constant | Value | Description |
|------|------|------|
| `CPU1_SP` | `0x770000` | Initial stack pointer for CPU 1 (at Ring 0 startup) |
| `CPU1_SP0` | `0x760000` | Ring 0 stack pointer for CPU 1 (set in the TSS SP0) |
| `CPU1_SP3` | `0x750000` | Ring 3 stack pointer for CPU 1 (corresponds to the TSS SP3) |

### Memory Pools

| Constant | Value | Description |
|------|------|------|
| `STACK_START` | `0x700000` | Start address of the stack pool for user tasks |
| `STACK_END` | `0x74ffff` | End address of the stack pool for user tasks (320KB) |
| `MEM_START` | `0x110000` | Start address of the user memory pool. Also the end of the kernel memory pool (kmem_alloc) |
| `MEM_END` | `0x6fffff` | End address of the user memory pool (about 6MB) |

### FDC Buffer

| Constant | Value | Description |
|------|------|------|
| `FDC_BUFFER` | `0x10000` | Buffer address for FDC DMA transfers (64KB). Within the ISA DMA 16MB constraint |

### Per-Task Kernel Stack

| Constant | Value | Description |
|------|------|------|
| `KERN_STACK_SIZE` | `4096` | Kernel stack size per task (4KB) |
| `KERN_STACK_BASE` | `0x750000` | Base address of the kernel stack area. Stack top of task N = `KERN_STACK_BASE + (N+1) * KERN_STACK_SIZE` |

## Structures and Types

None.

## Global Variables

None.

## Function Reference

None (a header file containing only constant definitions).

## Supplementary Notes

### Overall Memory Map

```
0x00000000 +---------------------------+
           | (reserved area)           |
0x00002000 | GDT (AL_GDT)              |
0x00002100 | IDT (AL_IDT)              |
0x00003000 | 16-bit kernel             |
           | (AL_KERNEL16)             |
0x00007C00 | Boot loader (AL_BOOT)     |
0x00010000 | FDC DMA buffer            |
           | (FDC_BUFFER)              |
0x00020000 | Kernel memory pool        |
           | (kmem_alloc, ~960KB)      |
           | Supervisor pages          |
0x00100000 +---------------------------+ 1MB
           |                           |
0x00110000 | User memory pool          |
           | (MEM_START - MEM_END)     |
0x00500000 | AL_MAX (legacy constant;  |
           |  actual memory usage      |
           |  exceeds this)            |
0x006FFFFF +---------------------------+
0x00700000 | User stack pool           |
           | (STACK_START-STACK_END)   |
0x0074FFFF +---------------------------+
0x00750000 | CPU1 Ring 3 stack         |
0x00760000 | CPU1 Ring 0 stack         |
0x00770000 | CPU1 initial stack        |
0x00780000 | CPU0 Ring 3 stack         |
0x00790000 | CPU0 Ring 0 stack         |
0x007A0000 | CPU0 initial stack        |
           +---------------------------+
```

### GDT Entry List

| Index | Selector | Purpose |
|--------------|----------|------|
| 0 | 0x00 | NULL descriptor |
| 1 | 0x08 | 16-bit kernel code |
| 2 | 0x10 | 16-bit kernel data (based at VGA VRAM 0xB8000) |
| 3 | 0x18 | 16-bit kernel stack |
| 4 | 0x20 | 32-bit kernel code (Ring 0) |
| 5 | 0x28 | 32-bit kernel data (Ring 0) |
| 6 | 0x30 | 32-bit kernel stack (Ring 0) |
| 7 | 0x38 | TSS0 (CPU 0) |
| 8 | 0x40 | TSS1 (CPU 1) |
| 9 | 0x48 | (unused) |
| 10 | 0x50 | (unused) |
| 11 | 0x58 | 32-bit user code (Ring 3) |
| 12 | 0x60 | 32-bit user data (Ring 3) |
| 13 | 0x68 | 32-bit user stack (Ring 3) |
| 14 | 0x70 | syscall call gate |

### Selector Values and RPL

In user mode (Ring 3), RPL (Requested Privilege Level) bits are appended to the selector value:
- `CS = SEL_U32_C | 3 = 0x58 | 0x03 = 0x5B`
- `SS = SEL_U32_S | 3 = 0x68 | 0x03 = 0x6B`

### Stack Placement

Each CPU's stack is placed at 64KB intervals. Following x86 convention, the stacks grow downward:
- CPU 0: 0x7A0000 → downward
- CPU 1: 0x770000 → downward

# io.md

Target file: `i386/io.h`

## Overview

Constant definitions for x86 I/O port addresses. Gathers the port addresses of the various hardware devices (PIC, PIT, keyboard, FDC, DMA, VGA, NE2000) that the kernel manipulates directly.

The beginning of the file also includes definitions of interrupt vector numbers (BIOS standard), but after the kernel remaps the interrupt vectors these are not used directly (the `VECT_IRQ*` constants in `interrupt.h` are used instead).

## Constants and Macros

### Interrupt Vector Numbers (BIOS Standard)

| Constant | Value | Description |
|------|------|------|
| `VINTR_TIMER` | `0x08` | BIOS default vector for the timer (IRQ0) |
| `VINTR_KEY` | `0x09` | BIOS default vector for the keyboard (IRQ1) |
| `VINTR_FD` | `0x0e` | BIOS default vector for the floppy (IRQ6) |
| `VINTR_HD` | `0x76` | BIOS default vector for the hard disk (IRQ14) |

### 8259A PIC (Programmable Interrupt Controller)

| Constant | Value | Description |
|------|------|------|
| `IO_I8259_M` | `0x020` | Master PIC command port |
| `IO_I8259_MD` | `0x021` | Master PIC data port (IMR / ICW2-4) |
| `IO_I8259_S` | `0x0a0` | Slave PIC command port |
| `IO_I8259_SD` | `0x0a1` | Slave PIC data port (IMR / ICW2-4) |

### 6845 CRTC (CRT Controller) / VGA

| Constant | Value | Description |
|------|------|------|
| `IO_6845` | `0x3d4` | CRTC index register (color mode) |
| `IO_6845_V` | `0x3da` | VGA input status register 1 (color mode) |

### FDC (Floppy Disk Controller)

| Constant | Value | Description |
|------|------|------|
| `IO_FDC_CMD` | `0x3f0` | FDC command port base (status register A) |
| `IO_FDC_DOR` | `0x3f2` | Digital output register (motor control, drive select, reset) |
| `IO_FDC_STAT` | `0x3f4` | Main status register (checking FDC state) |
| `IO_FDC_DATA` | `0x3f5` | Data register (sending/receiving command/parameter/result bytes) |

### DMA (Direct Memory Access) Controller

| Constant | Value | Description |
|------|------|------|
| `IO_DMA_ADDR` | `0x004` | Channel 2 address register (lower 16 bits, byte order) |
| `IO_DMA_COUNT` | `0x005` | Channel 2 word count register (number of transfer bytes - 1) |
| `IO_DMA_INIT` | `0x00a` | Single mask register (mask/unmask a channel) |
| `IO_DMA_STAT1` | `0x00b` | Mode register (transfer direction and mode setting) |
| `IO_DMA_STAT2` | `0x00c` | Flip-flop clear register (byte order reset) |
| `IO_DMA_TOP` | `0x081` | Channel 2 page register (upper address bits 16-23) |

### 8253/8254 PIT (Programmable Interval Timer)

| Constant | Value | Description |
|------|------|------|
| `IO_TIMER_0` | `0x40` | Counter 0 data port (system timer) |
| `IO_TIMER_1` | `0x41` | Counter 1 data port (DRAM refresh) |
| `IO_TIMER_2` | `0x42` | Counter 2 data port (speaker) |
| `IO_TIMER_C` | `0x43` | Control register (mode command register) |

### PS/2 Keyboard Controller

| Constant | Value | Description |
|------|------|------|
| `IO_KEY` | `0x60` | Keyboard data port (reading scan codes, sending commands) |
| `IO_KEY_CNT` | `0x61` | System control port B (keyboard controller status) |
| `IO_KEY_CS` | `0x64` | Keyboard controller command/status port |

### PCMCIA

| Constant | Value | Description |
|------|------|------|
| `IO_PCC_INDEX` | `0x3e0` | PCMCIA controller index register |
| `IO_PCC_DATA` | `0x3e1` | PCMCIA controller data register |

### NE2000-Compatible NIC / DP8390

| Constant | Value | Description |
|------|------|------|
| `IO_NE2000` | `0x300` | Base address of the NE2000-compatible NIC |
| `IO_DP8390` | `0x300` | Base address of the DP8390 NIC (same value as `IO_NE2000`) |

## Structures and Types

None.

## Global Variables

None.

## Function Reference

None (a header file containing only constant definitions).

## Supplementary Notes

### I/O Port Access Functions

Access to I/O ports is done with the following inline assembly functions (defined in klib.h, etc.):

- `outb(port, val)` -- output 1 byte to the specified port
- `inb(port)` -- input 1 byte from the specified port

### Port Address Conventions

- Conforms to the standard I/O port addresses of IBM PC/AT compatibles
- Channel 2 of the DMA controller is used exclusively for the FDC
- VGA text VRAM (0xB8000) is accessed via memory-mapped I/O, not via I/O ports

### Usage

| Device | Driver file | Main ports |
|----------|-----------------|------------|
| PIC | `i8259.c` | 0x20, 0x21, 0xa0, 0xa1 |
| PIT | `timer.c` | 0x40, 0x43 |
| Keyboard | `keyboard.c` | 0x60, 0x64 |
| FDC | `floppy.c` | 0x3f2, 0x3f4, 0x3f5 |
| DMA | `floppy.c` | 0x004, 0x005, 0x00a, 0x00b, 0x00c, 0x081 |
| VGA | `video.c` | 0x3d4, 0x3da |

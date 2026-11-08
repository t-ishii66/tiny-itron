# boot/boot.s

Target file: `i386/boot/boot.s`

## Overview

The BIOS boot loader. It is the first-stage boot loader placed in the first sector (512 bytes) of the floppy disk. After being loaded by the BIOS at address 0x7C00, it copies itself to 0x70000 to relocate, then reads the kernel image from the floppy disk into memory (0x200:0000 = physical address 0x2000 onward). After loading completes, it transfers control to start.s (0x300:0000 = physical address 0x3000) with a far jump.

The BIOS boot signature 0xAA55 is placed at offset 510 at the end of the file so that the BIOS can recognize it as a bootable sector.

## Constants and Macros

| Name | Value | Description |
|------|------|------|
| `b_base` | `0x07C0` | Segment address where the BIOS loads the boot sector (0x07C0:0000 = physical 0x7C00) |
| `m_base` | `0x7000` | Segment address of the boot loader's relocation destination (0x7000:0000 = physical 0x70000) |
| `kt_base` | `0x0200` | Initial segment address of the kernel load destination (0x0200:0000 = physical 0x2000) |
| `s_base` | `0x0300` | Segment address of the second boot (start.s) (0x0300:0000 = physical 0x3000) |
| `delta_seg` | `0x1000` | Value added during segment rotation (countermeasure for crossing a 64KB boundary; 0x1000 segments = 64KB) |

## Label and Routine Reference

### start

```asm
start:
    movw  $b_base, %ax
    movw  %ax, %ds
    movw  %ax, %ss
    movw  $1024, %sp
```

**Summary:** Entry point of the boot loader. Executed immediately after being loaded by the BIOS at physical address 0x7C00.

**Processing:**

1. Set DS and SS to `b_base` (0x07C0), and set SP to 1024 (0x0400). The stack is placed around 0x07C0:0400 = physical 0x8000
2. Copy the 512-byte boot sector to `m_base` (0x7000:0000 = physical 0x70000) (`rep movsb`)
3. Far jump to the relocation destination with `ljmp $m_base, $jumphere`; from then on, the copied code is executed

**Caller:** BIOS (boot sequence at power-on)

**Notes:** By relocating itself, it makes the original memory area around 0x7C00 available to be overwritten when the kernel is loaded.

### jumphere

```asm
jumphere:
    movw  $m_base, %ax
    movw  %ax, %ds
    movw  %ax, %es
    movw  %ax, %ss
    movw  $1024, %sp
```

**Summary:** Entry point after relocation. Resets the segment registers at the relocation destination.

**Processing:**

1. Set DS, ES, SS to `m_base` (0x7000), and set SP to 1024
2. Display the boot message ("Booting TinyITRON 1.0.0 Copyright (c) 2000 by t-ishii66") with `puts`
3. Initialize the floppy disk controller parameters with `init_fd`
4. Read the kernel image from the floppy with `load`
5. Display the "Second Boot ..." message
6. Far jump to the kernel's start.s (0x300:0000 = physical 0x3000) with `ljmp $0x300, $0`

**Caller:** Far jump from `start`

### puts

```asm
puts:
    pushw  %bp
    movw   %sp, %bp
    pushw  %bx
    pushw  %cx
    movw   4(%bp), %bx
```

**Summary:** Outputs a NULL-terminated string to the console via BIOS INT 10h.

**Arguments:** Receives a string pointer (16-bit offset) via the stack.

**Processing:**

1. Get the string pointer passed as an argument
2. Call `putc` one character at a time to output it
3. Finish when NULL (0x00) is reached

**Callers:** `jumphere`, `readsect`

### putc

```asm
putc:
    pushw  %bx
    movb   $0x0e, %ah
    movb   $2, %bl
    int    $0x10
    popw   %bx
    ret
```

**Summary:** Displays one character on the screen with BIOS INT 10h (AH=0x0E: teletype output).

**Arguments:** The character code to output is set in the AL register beforehand.

**Processing:**

1. Set AH=0x0E (teletype output), BL=2 (display color: green)
2. Issue INT 10h to output the character

**Caller:** `puts`

### load

```asm
load:
    movw  $kt_base, %ax
    movw  %ax, %es
    movw  $0x1, %ax
    movw  $0x0000, %bx
load_1:
    ...
```

**Summary:** The main loop that reads the kernel image from the floppy disk into memory.

**Processing:**

1. Set ES to `kt_base` (0x0200), making the load destination address 0x0200:0000 (physical 0x2000)
2. Starting from logical sector number 1 (sector 0 is the boot sector itself), read one sector at a time with `readsect`
3. On each read, add 512 bytes to BX and increment the logical sector number AX
4. If BX exceeds 0xFFFF and wraps around (detected with `testw $0xffff, %bx`), add `delta_seg` (0x1000 = 64KB) to ES to perform segment rotation
5. Loading completes when the logical sector number reaches 300 (299 sectors, sectors 1–299; a kernel image of 299 × 512 = 153,088 bytes ≈ 150KB)

**Caller:** `jumphere`

**Notes:** The load size is fixed at 299 sectors (about 150KB). If the kernel size changes, this value needs to be adjusted.

### readsect

```asm
readsect:
    pushw  %bp
    movw   %sp, %bp
    movw   4(%bp), %ax
    movb   $36, %dl
    divb   %dl
```

**Summary:** Computes a CHS (cylinder-head-sector) address from a logical sector number and reads one sector from the floppy disk with BIOS INT 13h (AH=02h).

**Arguments:** Receives a logical sector number (16 bits) via the stack.

**Processing:**

1. Convert the logical sector number to CHS:
   - Quotient of `logical sector / 36` = cylinder number, remainder = head * 18 + sector
   - Divide the remainder by `/ 18`; quotient = head number, remainder = sector number
   - Since the sector number is 1-based, add 1 with `incb %cl`
2. Issue INT 13h (AH=02h: read sectors, AL=1: 1 sector, DL=0: drive A:)
3. Display read progress with spinner characters (`-\|/`). If the carry flag is set, display "Read Sector Error"

**Caller:** `load` (inside the load_1 loop)

**Notes:**
- Uses CHS parameters (18 sectors/track, 2 heads) that assume a 1.44MB floppy disk
- The upper 2 bits of the cylinder number are ignored (there is a "warning" in the comments)

### init_fd

```asm
init_fd:
    pushw  %es
    movw   $0x78, %bx
    movw   $0, %ax
    movw   %ax, %es
    movw   $fd144, %es:(%bx)
    movw   %ds, %es:2(%bx)
    popw   %es
    ret
```

**Summary:** Sets up the parameter table for the floppy disk controller.

**Processing:**

1. Rewrite the floppy parameter table pointer in the BIOS data area (0x0000:0x0078, the INT 1Eh vector) to point to the `fd144` table inside the boot loader
2. `fd144` is the parameter table (11 bytes) for a 1.44MB floppy disk

**Caller:** `jumphere`

### loop0

```asm
loop0:
    jmp  loop0
```

**Summary:** Infinite loop. It is never reached after the far jump, but it is placed there for safety.

## Data Definitions

| Name | Contents | Description |
|------|------|------|
| `fd144` | `0xaf, 2, 25, 2, 36, 0x1b, 0xff, 0x54, 0xf6, 15, 8` | 1.44MB floppy disk parameter table |
| `secondboot` | `"\r\nSecond Boot ...\r\n"` | Message before transitioning to the kernel |
| `message` | `"Booting TinyITRON 1.0.0 Copyright (c) 2000 by t-ishii66\r\n"` | Boot message |
| `readerr` | `"Read Sector Error\r\n"` | Read error message |
| `dot0`, `dot1` | Backspace + spinner character | For progress display |
| `dot_data` | `"-\|/"` | Spinner animation characters |
| `dot` | `.word 0x0000` | Spinner counter |

## Supplementary Notes

### Memory Map (at Boot)

```
0x00000 - 0x01FFF  BIOS data area
0x02000 - 0x020FF  GDT (table.s)
0x02100 - 0x028FF  IDT
0x03000 - 0x033FF  start.s (16-bit kernel)
0x03400 -          run.s + kernel body (32-bit)
0x07C00 - 0x07DFF  Boot sector (BIOS load destination, relocated later)
0x70000 - 0x701FF  Boot sector relocation destination
```

### Boot Sequence

1. The BIOS loads the boot sector at 0x7C00
2. `start` → copies itself to 0x70000 → far jump to `jumphere`
3. Read sectors 1–299 from the floppy into 0x2000 onward
4. Transition to start.s with `ljmp $0x300, $0`

### Boot Signature

```asm
.org  510
.word 0xaa55
```

The BIOS boot signature 0xAA55 is placed at offsets 510-511. The BIOS checks this signature to determine that the sector is bootable.

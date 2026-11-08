# start.s

Target file: `i386/start.s`

## Overview

The second-stage boot loader. It performs the transition from 16-bit real mode to 32-bit protected mode. Control is passed to this code, placed at physical address 0x3000, by boot.s's `ljmp $0x300, $0`. It enables the A20 line, loads GDTR/IDTR, transitions to protected mode by setting the PE bit in CR0, and far jumps to the 32-bit code segment.

When the AP (Application Processor, CPU 1) starts up, the SIPI (Startup IPI) vector is also set to 0x03 (= physical 0x3000), so this code is executed again. After transitioning to protected mode by the same procedure, the AP reaches run.s, which distinguishes BSP/AP by the value of `cpu_num`.

## Constants and Macros

| Name | Value | Description |
|------|------|------|
| `b_base` | `0x07C0` | Segment address of the boot sector (unused) |
| `s_base` | `0x0300` | Segment address of start.s itself (0x0300:0000 = physical 0x3000) |
| `k_base` | `0x3400` | Kernel entry point (linear address; used in the protected-mode far jump) |
| `ks_base` | `0x2000` | GDT base linear address (unused constant) |

## Label and Routine Reference

### start

```asm
start:
    movw  $s_base, %ax
    movw  %ax, %ds
    movw  %ax, %es
    movw  $0x1000, %ax
    movw  %ax, %ss
    movw  $1024, %sp
```

**Summary:** The entry point. Initializes the segment registers in real mode and prepares for the transition to protected mode.

**Processing:**

1. Set DS, ES to `s_base` (0x0300). This makes data references within the code resolve correctly
2. Set SS to 0x1000 and SP to 1024. The stack is placed around 0x1000:0400 = physical 0x10400
3. Disable interrupts with `cli` (a safety measure before changing IDTR)
4. Call `a20_init` to enable the A20 line
5. Load IDTR with `lidt idt_ptr` (IDT base address: 0x2100, limit: 2047)
6. Load GDTR with `lgdt gdt_ptr` (GDT base address: 0x2000, limit: 255)
7. Set the PE bit (bit 0) of CR0 to transition to protected mode
8. Far jump to `flush_start` in the 16-bit code segment (selector 0x08) to flush the prefetch queue

**Callers:** boot.s (`ljmp $0x300, $0`), the SMP SIPI (vector 0x03)

### flush_start

```asm
flush_start:
    movw  $0x10, %ax
    movw  %ax, %ds
    movw  %ax, %es
    movw  $0x18, %ax
    movw  %ax, %ss
```

**Summary:** The first 16-bit code after the transition to protected mode. Switches the data segments and stack segment to protected-mode selectors.

**Processing:**

1. Set DS, ES to 0x10 (SEL_K16_D: 16-bit kernel data segment, base 0xB8000 = VGA)
2. Set SS to 0x18 (SEL_K16_S: 16-bit kernel stack segment)
3. Far jump to offset `k_base` (0x3400) in selector 0x20 (SEL_K32_C: 32-bit kernel code segment). This reaches the entry point of run.s

**Notes:** The far jump is encoded directly as the byte sequence `0xEA` + offset `k_base` (0x3400) + selector `0x20`. It uses direct byte encoding rather than the assembler's `ljmp` directive, but the offset value references the constant defined by `.equ k_base, 0x3400`.

### a20_init

```asm
a20_init:
    call  a20_init_wait
    movb  $0xd1, %al
    movw  $0x64, %dx
    outb  %al, %dx
    call  a20_init_wait
    movb  $0xdf, %al
    movw  $0x60, %dx
    outb  %al, %dx
    call  a20_init_wait
    ret
```

**Summary:** Enables the A20 line. When the A20 line is disabled, addresses at or above 1MB cannot be accessed.

**Processing:**

1. Send command 0xD1 (write output port command) to port 0x64 of the keyboard controller (8042)
2. Send data 0xDF to port 0x60. This enables the A20 line (0xDF = all bits set; bit 1 enables the A20 gate)
3. Before each operation, wait for the controller to be ready with `a20_init_wait`

**Caller:** `start`

**Notes:** This is the method of enabling A20 via the keyboard controller. The Fast A20 (port 0x92) method is not used.

### a20_init_wait

```asm
a20_init_wait:
    movw  $0x64, %dx
    inb   %dx, %al
    andb  $0x02, %al
    jnz   a20_init_wait
    ret
```

**Summary:** Waits until the input buffer of the keyboard controller (8042) is empty.

**Processing:**

1. Read status port 0x64
2. Poll until bit 1 (Input Buffer Full) becomes 0
3. Return once the controller can accept commands

**Caller:** `a20_init`

### hello

```asm
hello:
    movb  $0x0e, %ah
    movb  $0x39, %al
    movb  $2, %bl
    int   $0x10
    ret
```

**Summary:** A debugging routine. Displays the character '9' (ASCII 0x39) on the screen via BIOS INT 10h.

**Caller:** Inserted manually when debugging (normally unused)

### error

```asm
error:
    jmp  error
```

**Summary:** Infinite loop on error. For debugging.

## Data Definitions

### gdt_ptr

```asm
.align  4
gdt_ptr:  .word  256-1
          .word  0x2000, 0x0
```

**Summary:** The GDT descriptor loaded into GDTR.

| Field | Value | Description |
|-----------|------|------|
| Limit | 255 (256 - 1) | GDT size = 256 bytes (32 entries x 8 bytes) |
| Base address | 0x00002000 | Linear address of the GDT (the address where table.s is placed) |

### idt_ptr

```asm
.align  4
idt_ptr:  .word  2047
          .word  0x2100
          .word  0x0
```

**Summary:** The IDT descriptor loaded into IDTR.

| Field | Value | Description |
|-----------|------|------|
| Limit | 2047 (0x7FF) | IDT size = 2048 bytes (256 entries x 8 bytes) |
| Base address | 0x00002100 | Linear address of the IDT |

## Supplementary Notes

### Far Jump Encoding

In start.s, there are two places where a far jump is encoded directly with `.byte` directives rather than the `ljmp` mnemonic:

```asm
# 16-bit → protected mode flush
.byte  0xea
.word  flush_start
.word  0x08          # SEL_K16_C (16-bit kernel code)

# 16-bit → 32-bit jump
.byte  0xea
.word  k_base        # 0x3400 (= -Ttext in Makefile)
.word  0x20          # SEL_K32_C (32-bit kernel code)
```

This is a workaround because a 16-bit-mode assembler may not correctly generate a far jump to a 32-bit selector.

### Protected Mode Transition Sequence

1. `cli` - disable interrupts
2. Enable the A20 line
3. Load IDTR (IDT base: 0x2100)
4. Load GDTR (GDT base: 0x2000)
5. CR0.PE = 1 (enable protected mode)
6. Far jump (flush prefetch queue + load CS)
7. Set DS, ES, SS to protected-mode selectors
8. Transition to the 32-bit code segment (run.s) with a far jump

### Reuse for SMP

Because the AP (CPU 1) starts executing from physical address 0x3000 via the SIPI, this start.s code is executed again. The AP also transitions to protected mode using the same GDT/IDT, and in run.s it checks `cpu_num` and branches to the AP-specific path.

### .org Directive

```asm
.org  1024
```

At the end of the file, the size is fixed at 1024 bytes. This settles the size occupied by start.s within the kernel image, and guarantees that the offset of the subsequent run.s (0x3400) is correct.

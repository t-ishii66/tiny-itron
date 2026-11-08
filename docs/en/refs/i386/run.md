# run.s

Target file: `i386/run.s`

## Overview

The entry point for 32-bit protected mode. Control is passed to this code, placed at linear address 0x3400, by a far jump from start.s (`ljmp $0x20, $0x3400`). It sets the data segments (DS, ES, FS, GS) and the stack segment (SS) to the 32-bit kernel selectors, checks the global variable `cpu_num`, and branches into the BSP (CPU 0) and AP (CPU 1) paths. After setting up the stack for each CPU, it calls the C function `main()`.

## Label and Routine Reference

### run

```asm
run:
    cli
    mov  $0x28, %ax
    mov  %ax, %ds
    mov  %ax, %es
    mov  %ax, %fs
    mov  %ax, %gs
    mov  $0x30, %ax
    mov  %ax, %ss
    cmpl $0, cpu_num
    jne  ap_entry
    movl $0x07a0000, %esp
    cli
    call main
    jmp  halt
```

**Summary:** The entry point for 32-bit protected mode. Performs initialization common to the BSP and AP, and branches according to the CPU number.

**Processing:**

1. Disable interrupts with `cli`
2. Set DS, ES, FS, GS to 0x28 (SEL_K32_D: 32-bit kernel data segment, base 0x0, limit 4GB)
3. Set SS to 0x30 (SEL_K32_S: 32-bit kernel stack segment)
4. Check the global variable `cpu_num`:
   - `cpu_num == 0`: BSP path. Set ESP to 0x7A0000 (CPU0_SP) and call `main()`
   - `cpu_num != 0`: AP path (jump to `ap_entry`)
5. If it returns from `main()`, it enters the infinite loop at the `halt` label

**Caller:** start.s (far jump `ljmp $0x20, $0x3400`)

**Notes:**

- `cli` is called twice (on entry and immediately before `call main`). The second `cli` is a redundant call for safety
- `cpu_num` is referenced as an external variable (`.extern cpu_num`). It is 0 at the BSP's initial startup, and the BSP sets it to 1 before starting the AP

### ap_entry

```asm
ap_entry:
    movl  $0x0770000, %esp
    cli
    call  main
```

**Summary:** The entry point for the AP (CPU 1). Sets up the AP's dedicated stack and calls `main()`.

**Processing:**

1. Set ESP to 0x770000 (CPU1_SP). It uses a stack area different from the BSP's to prevent stack contention
2. Disable interrupts with `cli`
3. Call `main()`. Inside `main()`, `cpu_num` is checked and it enters the AP initialization path (`smp_ap_init()`)

**Caller:** Within the `run` label, when `cpu_num != 0`

**Notes:** If it returns from `main()`, it enters the infinite loop at the `halt` label.

### halt

```asm
halt:
    jmp  halt
```

**Summary:** Infinite loop. The fallback for when `main()` returns.

**Processing:** An infinite loop using JMP rather than the HLT instruction. The CPU is always in a busy state.

## Data Definitions

### stack_ptr

```asm
.data
.align  4
stack_ptr:
    .long  0x0070000    # offset
    .word  0x30          # selector
```

**Summary:** A data definition for a stack pointer. It is not referenced directly in the current code (legacy).

| Field | Value | Description |
|-----------|------|------|
| Offset | 0x0070000 | Stack offset |
| Selector | 0x30 | SEL_K32_S (32-bit kernel stack segment) |

## Supplementary Notes

### BSP and AP Stack Placement

| CPU | Stack top | Constant name | Remarks |
|-----|-------------|--------|------|
| CPU 0 (BSP) | 0x7A0000 | CPU0_SP | Around the 7.6MB point |
| CPU 1 (AP) | 0x770000 | CPU1_SP | Around the 7.4MB point |

Each CPU's stack is placed with a sufficient gap (0x30000 = 192KB). Since stacks grow downward, CPU 0's stack grows down from 0x7A0000, and CPU 1's stack grows down from 0x770000.

### Selector List

| Selector | Value | Name | Usage |
|---------|------|------|------|
| 0x28 | SEL_K32_D | 32-bit kernel data | Set in DS, ES, FS, GS |
| 0x30 | SEL_K32_S | 32-bit kernel stack | Set in SS |

### SMP Startup Flow

1. BSP: `start.s` → `run.s` (run) → `cpu_num == 0` → ESP = 0x7A0000 → `main()`
2. Inside the BSP's `main()`, `smp_init()` sends the SIPI to the AP and sets `cpu_num` to 1
3. AP: `start.s` (re-executed) → `run.s` (run) → `cpu_num != 0` → `ap_entry` → ESP = 0x770000 → `main()`
4. Inside the AP's `main()`, `smp_ap_init()` is called and performs AP-specific initialization

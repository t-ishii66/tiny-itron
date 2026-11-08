# main.c / mainP.h

Target files: `i386/main.c`, `i386/mainP.h`

## Overview

The kernel entry point. Both the BSP (CPU 0) and the AP (CPU 1) reach here.
It branches into the BSP path and the AP path based on the value of `cpu_num`.

In the BSP path, it executes i386 hardware initialization, ITRON kernel initialization, and task/TSS initialization
in order, and finally calls SMP initialization (`smp_init()`). Because `smp_init()`
sends the SIPI to the AP, starts the PIT/keyboard, and performs `start_first_task()`,
the `return 0` in `main()` is never reached.

In the AP path, it calls `smp_ap_init()`, which executes Local APIC initialization and
`start_second_task()`. This path also never reaches `return 0`.

## Constants and Macros

None (`mainP.h` contains only the static declaration of `all_init`).

## Structures and Types

None.

## Global Variables

None (references variables defined in other modules).

## Function Reference

### main

```c
int main(void)
```

**Summary:** The kernel entry point. Called from `run.s` after transitioning to Protected Mode.

**Arguments:** None

**Return value:** `int` -- always 0, but it is never actually reached.

**Processing:**

1. Disable interrupts with `ccli()`
2. If `cpu_num == 0` (BSP):
   - `all_init()` -- i386 hardware initialization
   - `page_init()` -- build page tables (identity mapping + U/S access control)
   - `page_enable()` -- load CR3 and enable paging with CR0.PG=1
   - `itron_init()` -- ITRON kernel initialization (task management structures, memory pools, scheduler)
   - `proc_init()` -- process structure initialization, creation of tasks 1/2/5/6
   - `tss_init()` -- TSS (Task State Segment) initialization (for both CPUs)
   - `cpu_num = 1` -- set so that the AP branches to the AP path when it enters `main()`
   - `smp_init()` -- SMP initialization (APIC setup, SIPI send, task startup)
3. If `cpu_num != 0` (AP):
   - `page_enable()` -- enable paging, sharing the page tables built by the BSP
   - `smp_ap_init()` -- AP-side Local APIC initialization and task startup

**Caller:** `run.s` (assembly startup code)

**Notes:**
- `itron_init()` must be called before `proc_init()`. In the reverse order, `tsk_init()` would zero-clear the task states, and the states set in `proc_init()` would be lost.
- Do not call `csti()` inside `main()`. Interrupts are enabled by `start_first_task()` / `start_second_task()` loading the EFLAGS (IF=1) of the fake pt_regs frame via `RESTORE_ALL` + `iret`.
- `cpu_num` is a global variable, and this relies on the sequence in which the AP reaches `main()` after the BSP sets `cpu_num = 1`.

---

### all_init

```c
static void all_init(void)
```

**Summary:** A static function that initializes the i386 hardware. Called only by the BSP.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. `idt_init()` -- initialize the IDT (Interrupt Descriptor Table)
2. `video_init()` -- initialize the 6845 CRT controller (VGA text mode)
3. Output the copyright notice with `printk()`
4. `i8259_init()` -- initialize the PIC (8259A)
5. `timer_init()` -- initialize the PIT (8254) timer
6. `key_init()` -- initialize the keyboard controller

**Caller:** `main()` (within the BSP path)

**Notes:**
- Declared `static` in `mainP.h`, so it can only be used within `main.c`.
- The order of initialization matters. `idt_init()` is called first, and the subsequent interrupt-related initialization depends on the IDT.

## Supplementary Notes

### Overall Flow of the Boot Sequence

```
BIOS → boot.s → start.s (switch to Protected Mode) → run.s → main()
  BSP: all_init → page_init → page_enable → itron_init → proc_init → tss_init → smp_init
    → SIPI → wait for AP startup → timer_start → key_start → start_first_task
  AP:  page_enable → smp_ap_init → APIC initialization → cpu_second=1 → start_second_task
```

### Contents of mainP.h

`mainP.h` contains only the `static` function prototype declaration of `all_init()`.
This is a C convention pattern of separating forward declarations of static functions into a private header.

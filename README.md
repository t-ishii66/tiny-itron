---
title: "tiny-itron"
description: "Custom bare-metal RTOS kernel for i386 (x86/IA-32) based on the Micro ITRON 4.0 specification. Runs SMP, multitasking, context switching, interrupts, and paging on QEMU in about 1,900 lines."
keywords: "tiny-itron, μITRON, ITRON, RTOS, real-time OS, bare metal, bare-metal kernel, kernel, OS kernel, i386, x86, IA-32, SMP, multitasking, context switch, interrupt, syscall, system call, QEMU, GDT, IDT, TSS, APIC, paging, scheduler, semaphore, data queue, message buffer, custom implementation, hobby OS, custom kernel, toy kernel, OS introduction, OS internals, open source, tutorial, documentation, GitHub"
lang: en
permalink: /
---

<img src="docs/images/top.jpg" width="800">

# tiny-itron

**日本語版: [README-jp.md](README-jp.md)**

> 📖 For a cleaner reading experience, view the documentation on GitHub Pages: **<https://t-ishii66.github.io/tiny-itron/>**

A custom bare-metal RTOS (real-time operating system) kernel for i386 (x86/IA-32) based on the [Micro ITRON 4.0 (μITRON)](https://www.ertl.jp/ITRON/SPEC/mitron4-e.html) specification. It implements SMP (2 CPUs), multitasking, interrupts, context switching, and paging, and runs on QEMU.
Originally created around 2000 as a hobby project; several changes were made to publish the kernel on GitHub.
It's a toy OS kernel, but you can try it immediately in a QEMU virtual environment. If you're looking for a textbook-style kernel study, this project may not have much to offer. However, if you enjoy programming and want to learn how boot sectors, GDT/IDT setup, and task scheduling actually work at the hardware level, we hope this can be of help.
AI was used to create the documentation. We believe it was generated mostly correctly, but there may be places where the explanation is insufficient and slipped through review. In that case, try asking your own AI to analyze the source code directly — that will likely give you the correct answer.

![](screenshot.png)

<!-- SEO intro added by setup-github-pages; review and adjust -->

If you have ever wanted to "**read and run a real OS kernel from start to finish**", to know on **i386 (x86/IA-32)** how the **boot sector**, **GDT/IDT/TSS setup**, **paging**, and **task scheduling** connect, or to "learn **SMP** and **context switching** from a small but real example" — this is a **custom OS kernel** for you. Topics covered include the **Micro ITRON 4.0 (μITRON)**-style **syscall (system call)**, **multitasking**, **interrupt handling** with **PIC / APIC**, **semaphores**, **data queues**, and **message buffers**, **VGA text mode**, and **GDB debugging** on **QEMU**.

<!-- /SEO intro -->

## Purpose of This Project

Most people learn how operating systems work from textbooks.
This project exists to **learn by playing with and running actual kernel code**.

tiny-itron borrows Micro ITRON 4.0 APIs such as tasks, semaphores, and data queues,
but does not aim to faithfully or completely implement the specification.
Only the service calls the demo uses are implemented, with names, arguments, function codes, and error codes matching the specification,
and detection of errors that rarely happen is omitted. This is a toy kernel — and that is precisely its advantage.

Being small (about 1,900 lines of C and assembly combined, 27 files) means you can
hold the entire system in your head. There is no abstraction layer hiding the hardware.
Trace a syscall from user space to the kernel, and every instruction is visible.
Add a single `printk` line to the scheduler and reboot — you'll see the result in seconds.

This project focuses on two themes that textbooks explain in theory
but rarely let you **get your hands on**:

- **The boot process** — from the BIOS loading the 512-byte boot sector,
  through the real mode → protected mode transition, GDT/IDT/TSS setup,
  paging, and PIC/APIC initialization, all the way to the first user task
  starting in Ring 3. Every step exists in the source code and is documented.

- **Multitasking on bare metal** — how the `SAVE_ALL`/`RESTORE_ALL` macros
  save and restore registers on per-task kernel stacks,
  how tasks switch just by putting the frame returned by `switch_task()` into ESP,
  how two CPUs cooperate with a single kernel lock,
  and how a keyboard interrupt wakes a task on another CPU.
  All of this can be observed in real time with GDB.

The goal is not production quality. The goal is that every constant has a reason,
every register save has a comment explaining *why*,
and every path from user space to hardware can be traced
with nothing but `grep` and `gdb`.

## Screenshot

When you run the kernel, QEMU displays a VGA text-mode screen:

```
  TinyITRON/386 SMP (2 CPU)                             [Ctrl+C to quit]
  ============================================================================

    Timer     tick =        398

  [CPU0] Task1 |  #      16    mbf: hello world

  [CPU0] Task3 |  #      16   [LOCK]---+
                                        \
                                         +---> Shared (sem 1)    #       21

  [CPU1] Task2 -  #      66   [BUSY]---+

  [CPU1] Task4 \  > hello world_


                      .---------.             .---------.
                      |  CPU 0  |             |  CPU 1  |
                      | Task1,3 |---[ BKL ]---| Task2,4 |
                      |  Idle5  |             |  Idle6  |
                      '---------'             '---------'
                            \                     /
                             '--- Shared Memory ---'

  Copyright (c) 2000-2026 t-ishii66. All rights reserved.
```

- **Task 1** and **Task 3** take turns running on CPU 0 via `wup_tsk`/`slp_tsk`
- **Task 3** (CPU 0) and **Task 2** (CPU 1) contend for a shared counter with a binary semaphore
  — the LOCK/BUSY state is displayed in real time
- **Task 4** echoes keyboard input at the highest priority on CPU 1,
  and on Enter sends the line to Task 1 via a message buffer (MBF)
- **Timer tick** is driven by the PIT (IRQ0) on CPU 0

For how to read the screen, see [docs/en/demo.md](docs/en/demo.md).

## v0.1.0: The same behavior in 1/5 of the code

v0.1.0 is a rewrite of the code that keeps exactly the same screen and the same behavior as v0.0.1.
The screen was compared side by side with v0.0.1, one 80 × 25 cell at a time, and confirmed to match in both characters and colors
(except for numbers that change over time).

| | v0.0.1 | v0.1.0 |
|---|---:|---:|
| Source files (.c / .h / .s) | 110 | 27 |
| Lines of code (excluding comments and blank lines) | 9,630 | 1,874 |
| Documentation (docs/jp + README-jp, lines) | 16 files, 10,547 (+ refs/ 62 files, 20,687) | 7 files, 2,157 |

Lines of code are counted with `tools/loc.py` (`tools/loc.py v0.0.1` counts the old version too).

What was used to make it shorter is not tricks but "cutting".

- ITRON features the demo does not use (event flags, mailboxes, mutexes, memory pools, etc.) are not implemented.
  Each is a variation of the same "wait queue and wakeup" as the semaphores, data queues, and message buffers that remain
- Errors that rarely happen (ID ranges, whether an object exists, etc.) are not detected
- Both the ready queue and the wait queues scan a table of 16 tasks instead of using linked lists
- Interrupt nesting is not counted (all gates are interrupt gates, so nesting does not happen)
- GDT generation and ELF conversion are not done by C tools; writing directly in `start.s` and `objcopy` suffice
- Devices that are not used (the floppy disk controller) are not included

The v0.0.1 code can be read at the tag `v0.0.1`.

## Setup

Tested on Ubuntu 24.04 LTS (amd64).

```bash
# Build tools (GCC, Make) + 32-bit support
sudo apt install build-essential gcc-multilib

# Emulator
sudo apt install qemu-system-x86

# Debugger (optional)
sudo apt install gdb
```

On macOS and similar, you can build inside an Ubuntu 24.04 (amd64) Docker container with the packages above installed.
See [docs/en/boot.md](docs/en/boot.md#2-build) for details.

## Build and Run

```bash
# Build
make

# Run on QEMU (2 CPUs)
./run.sh          # curses mode (VGA text shown in the terminal, Ctrl+C to quit)
./run.sh -g       # GTK window mode (Ctrl+Alt+G to release grab)
./run.sh -d       # record interrupt log to qemu.log
./run.sh -G       # GDB mode (waits for connection on port 1234)

# Clean build
make clean && make
```

## GDB Debugging

```bash
# Terminal 1
./run.sh -G

# Terminal 2
gdb i386/_kernel
(gdb) set architecture i386
(gdb) target remote :1234
(gdb) hbreak first_task       # hbreak instead of break, since the kernel is not loaded yet
(gdb) continue
(gdb) info threads            # both CPUs are visible
(gdb) print tsk[1]            # Task 1's TCB
(gdb) print shared_count      # shared counter protected by the semaphore
```

See [docs/en/debug.md](docs/en/debug.md) for details.

## Architecture

### Boot flow

```
BIOS
  ↓  loads sector 0 into 0x7C00
boot sector (boot.s)
  ↓  loads the kernel into 0x3000
start.s
  ↓  A20, GDT, protected mode
main() (CPU 0)
  ↓  paging, IDT, TSS, PIC, PIT, Local APIC, create Task 1
  ↓  wake CPU 1 with INIT / STARTUP ──▶ CPU 1: start.s → ap_main()
  ↓                                              paging, IDT, TSS, create Task 2
to the first task (to Ring 3 via RESTORE_ALL + iret)
```

### Privilege model

| Ring | CS | DS / SS | Role |
|------|------|------|------|
| 0 | 0x08 | 0x10 | Kernel |
| 3 | 0x1B | 0x23 | User tasks |

User tasks can touch only the user pages opened by paging (their own code and stacks).
Touching kernel data causes a #PF.

### Syscall and context switch

```
User task (Ring 3)                   Kernel (Ring 0)
slp_tsk()
  → call_kernel(TFN_SLP_TSK)
    → int $0x99  ──[gate]──▶  intr_syscall
                                  SAVE_ALL          registers to the task's kernel stack
                                  kernel_lock()
                                  c_intr_syscall()  → syscall_dispatch() → sys_slp_tsk()
                                intr_return
                                  switch_task()     → if needed, schedule() picks another task
                                                      and returns that task's frame
                                  ESP = returned frame
                                  kernel_unlock()
                                  RESTORE_ALL
                                  iret  ──────────▶  (another task) resumes in Ring 3
```

See [docs/en/interrupt.md](docs/en/interrupt.md#11-context-switch) for details.

### SMP

- **2 CPUs**: BSP (CPU 0) + AP (CPU 1), identified by Local APIC ID
- **External IRQs**: via the PIC (i8259) to CPU 0 only. The I/O APIC is not used
- **APIC timer**: about every 8.4 ms on both CPUs. To notice tasks woken by the other CPU
- **Kernel lock**: a single `xchgl` spinlock. Taken right after entering the kernel and released right before leaving
- **CPU affinity**: a task runs on the CPU that created it

See [docs/en/smp.md](docs/en/smp.md) for details.

## Source Layout

```
i386/             architecture-dependent code
  boot/boot.s       boot sector
  start.s           real mode → protected mode, GDT, entry for both CPUs
  kernel.ld         linker script (separates kernel and user sections)
  main.c            main() (CPU 0), ap_main() (CPU 1)
  intr.s            SAVE_ALL / RESTORE_ALL, interrupt and syscall entries, common exit
  interrupt.c       IDT, TSS, PIC, PIT, C interrupt handlers
  proc.c            task stacks and initial frames, switch_task()
  smp.c             Local APIC, starting CPU 1, APIC timer, kernel lock
  page.c            paging (identity mapping, user page protection)
  keyboard.c        keyboard (scan code → character → data queue)
  video.c           VGA text screen
  x86.h             selectors, inb / outb

kernel/           ITRON kernel
  kernel.h          TCB (T_TSK) and internal functions
  sched.c           task states, scheduler, wait queues, timeouts
  sys_tsk.c         cre_tsk, act_tsk, slp_tsk, wup_tsk, dly_tsk
  sys_sem.c         cre_sem, sig_sem, wai_sem, pol_sem
  sys_dtq.c         cre_dtq, ipsnd_dtq, rcv_dtq
  sys_mbf.c         cre_mbf, psnd_mbf, trcv_mbf
  syscall.c         function code → service, extended services
  user.c            demo tasks (run in Ring 3)

lib/lib.c         user-side service calls (invoke int $0x99)
include/itron.h   ITRON types, constants, packets, function codes
include/exd.h     extended services (screen output, etc.)
tools/loc.py      line counting
```

## Documentation

Japanese is the original (`docs/jp/`); English is a translation (`docs/en/`).

| Document | Contents |
|---|---|
| [boot.md](docs/en/boot.md) | Build, boot sector, transition to protected mode, memory map, paging |
| [interrupt.md](docs/en/interrupt.md) | IDT, PIC, PIT, exceptions, TSS, system calls, context switch, keyboard |
| [kernel.md](docs/en/kernel.md) | Task states, TCB, scheduler, timeouts, semaphores, data queues, and message buffers |
| [smp.md](docs/en/smp.md) | Starting CPU 1, Local APIC, APIC timer, kernel lock |
| [demo.md](docs/en/demo.md) | The demo screen, task layout, VGA output and extended services |
| [debug.md](docs/en/debug.md) | How to investigate with GDB and the QEMU monitor |

If reading for the first time, the order boot.md → interrupt.md → kernel.md → smp.md works well.

## ITRON Service Call Support

| Category | Implemented |
|---|---|
| Task management | cre_tsk, act_tsk |
| Task-dependent synchronization | slp_tsk, wup_tsk |
| Time management | dly_tsk |
| Semaphore | cre_sem, sig_sem, wai_sem, pol_sem |
| Data queue | cre_dtq, ipsnd_dtq (from interrupt handlers), rcv_dtq |
| Message buffer | cre_mbf, psnd_mbf, trcv_mbf |
| Extended (custom) | print_at, print_dec_at, clear_screen, fill_at, set_cursor, set_key_dtq |

Everything except `wai_sem` is used by the demo and has been verified by running it.
`wai_sem` was verified by temporarily modifying the demo.
For differences from the specification and the list of unimplemented calls, see [docs/en/kernel.md](docs/en/kernel.md#8-differences-from-the-μitron-40-specification).

## History

Created in 2000 by [t-ishii66](https://github.com/t-ishii66) as "SMP MicroITRON ver 4.0.0".
It was a hobby project: a personal implementation of the Micro ITRON 4.0 specification
for the i386 CPU on IBM PC/AT compatibles.

Revived as a public project in 2026:
detailed documentation was added, critical bugs in interrupt handling and SMP context switching
were fixed, and a multitasking demo was built that lets you observe
the kernel's behavior in real time (v0.0.1).

In 2027, the same demo was rewritten in short, readable code (v0.1.0).

## License

Free software. See source files for copyright notices.

## Credits

- 2000 version programming: t-ishii66
- 2026 version interrupt architecture, SMP fixes: Claude Opus 4.6, t-ishii66
- Documentation: Claude Opus 4.6
- Code review: t-ishii66
- Documentation review: t-ishii66
- Debug extensions: Claude Opus 4.6
- 2027 version (v0.1.0) rewrite and documentation: Claude Opus 5.5, t-ishii66

Copyright(C) 2000-2026 t-ishii66. All rights reserved.

## References

- [Micro ITRON 4.0 Specification](https://www.ertl.jp/ITRON/SPEC/mitron4-e.html) (English)
- [ITRON Project](https://www.ertl.jp/ITRON/) — designed by Prof. Ken Sakamura, University of Tokyo
- [Intel i386 Programmer's Reference Manual](https://css.csail.mit.edu/6.858/2014/readings/i386.pdf)
- [OSDev Wiki](https://wiki.osdev.org/) — the standard reference for bare-metal x86 programming

## Keywords

`RTOS` `real-time OS` `ITRON` `Micro ITRON` `μITRON` `i386` `x86` `IA-32`
`bare metal` `OS kernel` `SMP` `multiprocessor` `context switch` `multitasking`
`boot sector` `GDT` `IDT` `TSS` `PIC` `APIC` `paging` `interrupt handling` `task scheduling`
`QEMU` `education` `learning` `tutorial`

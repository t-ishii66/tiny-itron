# Source Code Reference Index

Technical references corresponding to every source file of the tiny-itron kernel.

## i386/ --- Hardware-Dependent Layer

### Boot and Startup

| Reference | Target file | Overview |
|-------------|-------------|------|
| [boot-boot](i386/boot-boot.md) | boot/boot.s | BIOS boot loader |
| [start](i386/start.md) | start.s | Real mode → protected mode transition |
| [run](i386/run.md) | run.s | 32-bit entry point |
| [table](i386/table.md) | table.s, 386.s | GDT definition |

### Core

| Reference | Target file | Overview |
|-------------|-------------|------|
| [main](i386/main.md) | main.c, mainP.h | Kernel main |
| [386](i386/386.md) | 386.c, 386.h, 386P.h | Segment and gate descriptors |
| [intr](i386/intr.md) | intr.s | Interrupt handlers (save/restore) |
| [interrupt](i386/interrupt.md) | interrupt.c/h/P.h | Interrupt management |
| [proc](i386/proc.md) | proc.c/h/P.h | Process management |
| [tss](i386/tss.md) | tss.c/h/P.h | Task State Segment |
| [smp](i386/smp.md) | smp.c/h/P.h | SMP support (APIC) |
| [page](i386/page.md) | page.c/h/P.h | Paging (identity mapping) |
| [syscall](i386/syscall.md) | syscall.c | syscall dispatcher (i386 layer) |
| [kernelval](i386/kernelval.md) | kernelval.c/h | Global variables |

### Device Drivers

| Reference | Target file | Overview |
|-------------|-------------|------|
| [i8259](i386/i8259.md) | i8259.c/h/P.h | PIC (8259A) |
| [timer](i386/timer.md) | timer.c/h/P.h | PIT (8253) timer |
| [keyboard](i386/keyboard.md) | keyboard.c/h/P.h | PS/2 keyboard |
| [floppy](i386/floppy.md) | floppy.c/h/P.h | Floppy disk |
| [video](i386/video.md) | video.c/s/h/P.h | VGA text mode |

### Utilities

| Reference | Target file | Overview |
|-------------|-------------|------|
| [klib](i386/klib.md) | klib.s, klib.h | Kernel library (I/O, CLI/STI) |
| [addr](i386/addr.md) | addr.h | Memory map and selectors |
| [io](i386/io.md) | io.h | I/O port definitions |

### Host Tools

| Reference | Target file | Overview |
|-------------|-------------|------|
| [genasm](i386/genasm.md) | genasm.c | GDT binary generation |
| [elf](i386/elf.md) | elf.c | ELF loader |

## kernel/ --- ITRON Kernel

### Core

| Reference | Target file | Overview |
|-------------|-------------|------|
| [kernel](kernel/kernel.md) | kernel.c/h | Kernel initialization |
| [syscall](kernel/syscall.md) | syscall.c, syscallP.h | syscall dispatch table |
| [sched](kernel/sched.md) | sched.c/h | Scheduler |
| [pool](kernel/pool.md) | pool.c/h/P.h | Memory pool management |
| [user](kernel/user.md) | user.c | User tasks (demo) |
| [sys_exd](kernel/sys_exd.md) | sys_exd.c | Non-ITRON extension syscalls |
| [types](kernel/types.md) | types.h, val.h | Kernel-internal data structures |

### Task Management

| Reference | Target file | Overview |
|-------------|-------------|------|
| [sys_tsk](kernel/sys_tsk.md) | sys_tsk.c/h | Task management syscalls |

### Synchronization and Communication

| Reference | Target file | Overview |
|-------------|-------------|------|
| [sys_sem](kernel/sys_sem.md) | sys_sem.c/h | Semaphores |
| [sys_flg](kernel/sys_flg.md) | sys_flg.c/h | Event flags |
| [sys_dtq](kernel/sys_dtq.md) | sys_dtq.c/h | Data queues |
| [sys_mbx](kernel/sys_mbx.md) | sys_mbx.c/h | Mailboxes |
| [sys_mtx](kernel/sys_mtx.md) | sys_mtx.c/h | Mutexes |
| [sys_mbf](kernel/sys_mbf.md) | sys_mbf.c/h | Message buffers |
| [sys_por](kernel/sys_por.md) | sys_por.c/h | Rendezvous ports |

### Memory Management

| Reference | Target file | Overview |
|-------------|-------------|------|
| [sys_mpf](kernel/sys_mpf.md) | sys_mpf.c/h | Fixed-size memory pools |
| [sys_mpl](kernel/sys_mpl.md) | sys_mpl.c/h | Variable-size memory pools |

### Time Management

| Reference | Target file | Overview |
|-------------|-------------|------|
| [sys_tim](kernel/sys_tim.md) | sys_tim.c/h | System time |
| [sys_cyc](kernel/sys_cyc.md) | sys_cyc.c/h | Cyclic handlers |
| [sys_alm](kernel/sys_alm.md) | sys_alm.c/h | Alarm handlers |
| [sys_ovr](kernel/sys_ovr.md) | sys_ovr.c/h | Overrun handlers |

### System Management

| Reference | Target file | Overview |
|-------------|-------------|------|
| [sys_rdq](kernel/sys_rdq.md) | sys_rdq.c/h | Ready queue and CPU control |
| [sys_isr](kernel/sys_isr.md) | sys_isr.c/h | Interrupt service routines |
| [sys_tex](kernel/sys_tex.md) | sys_tex.c | Task exception handling |
| [sys_sns](kernel/sys_sns.md) | sys_sns.c/h | Sense functions (stubs) |

## lib/ --- User Library

| Reference | Target file | Overview |
|-------------|-------------|------|
| [lib_tsk](lib/lib_tsk.md) | lib_tsk.c | Task management wrappers |
| [lib_sem](lib/lib_sem.md) | lib_sem.c | Semaphore, flag, DTQ and MBX wrappers |
| [lib_tim](lib/lib_tim.md) | lib_tim.c | Time management wrappers |
| [lib_int](lib/lib_int.md) | lib_int.c | Interrupt and system management wrappers |
| [lib_mbf](lib/lib_mbf.md) | lib_mbf.c | MTX, MBF, POR, MPF and MPL wrappers |
| [lib_exd](lib/lib_exd.md) | lib_exd.c | Non-ITRON extension wrappers |

## include/ --- Common Headers

| Reference | Target file | Overview |
|-------------|-------------|------|
| [itron](include/itron.md) | itron.h | ITRON API types, constants and function codes |
| [types](include/types.md) | types.h | ITRON standard data structures |
| [config](include/config.md) | config.h | Kernel configuration constants |
| [syscall](include/syscall.md) | syscall.h | syscall constants |
| [stdio](include/stdio.md) | stdio.h | Memory management structures and printk |
| [exd](include/exd.md) | exd.h | Non-ITRON extension API |

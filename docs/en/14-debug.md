# Debugging: GDB and the QEMU Monitor

This document explains how to examine the state of the running kernel and tasks using the features of GDB and QEMU.
The commands and outputs shown here were verified by actually running them in QEMU.

---

## 1. Starting and connecting

```bash
# Terminal 1: start QEMU waiting for GDB (the CPUs stay stopped)
./run.sh -G

# Terminal 2
gdb i386/_kernel
(gdb) set architecture i386
(gdb) target remote :1234
(gdb) hbreak first_task
(gdb) continue
```

- `./run.sh -G` passes `-s -S` to QEMU. `-s` waits for GDB on TCP port 1234, and `-S` starts with the CPUs stopped
- `i386/_kernel` is the ELF file as linked. Since it is built with `-g`,
  it contains function names, variable names, and line numbers ([boot.md §2](boot.md#2-build))
- If you built inside a Docker container, the source directory recorded in the debug information
  (e.g. `/src/i386`) does not exist on the host. Running `(gdb) directory i386 kernel lib` at the top of the project
  makes GDB look for sources there
- On x86_64 Linux, connect with `gdb`; on macOS, connect with a cross GDB such as `i386-elf-gdb`.
  `set architecture i386` is needed to tell a 64-bit GDB that this is 32-bit code

### 1.1 Use hbreak instead of break

At the time of connecting, the kernel has not yet been loaded into memory (the CPU is at the BIOS entry 0xFFF0).
`break` creates a breakpoint by rewriting the instruction at that address.
So when boot.s later loads the kernel, it gets overwritten and execution does not stop.
`hbreak` uses the CPU's debug registers, so it stops regardless of the memory contents.

There are only 4 debug registers, so at most 4 `hbreak`s can be set at once.
Once execution has stopped at `first_task` or the like, the kernel has already been loaded, so `break` can also be used.

---

## 2. The two CPUs

GDB shows each CPU as one thread.

```
(gdb) info threads
  Id   Target Id                    Frame
* 1    Thread 1.1 (CPU#0 [running]) switch_task (frame=0x1a8e8 <kernel_stack+8136>) at proc.c:108
  2    Thread 1.2 (CPU#1 [running]) xchg (lock=0x2992c <kernel_lk>, value=1) at smp.c:144
```

In this example, CPU 0 is running `switch_task` inside the kernel, and CPU 1 is waiting in
`xchg` for the kernel lock to become free ([smp.md §5](smp.md#5-kernel-lock)).
Switching to CPU 1 with `thread 2` lets you see CPU 1's registers and backtrace.

When stopped at `main()`, CPU 1 has not been woken up yet, so it shows `[halted]`.

---

## 3. Looking at task states

### 3.1 Main variables

| Expression | Contents | Example |
|----|------|-----|
| `print run_tskid` | Task ID each CPU is running | `{1, 2}` |
| `print tsk[3]` | Task 3's TCB ([kernel.md §3](kernel.md#3-tcb-task-control-block)) | Below |
| `print switch_request` | Switch requests | `{0, 1}` |
| `print timer_ticks` | Number of PIT interrupts | |
| `print shared_count` | Shared counter protected by the semaphore (demo) | |
| `print task_count` | Loop count per task (demo) | `{0, 0, 1, 0, 0, 0, 0}` |
| `print key_dtq_id` | Data queue keys are sent to | `2` |
| `print $cs` | The current CS. 27 (0x1B) means Ring 3, 8 means Ring 0 | |

```
(gdb) print tsk[1]
$3 = {tskstat = 1, tskwait = 0, wobjid = 0, wait_buf = 0x0, tskpri = 15, cpu = 0,
      order = 1, wupcnt = 0, lefttmo = 0, kern_esp = 108776}
```

`tskstat` and `tskwait` are displayed as numbers. Look up the meaning of the values in the definitions in `include/itron.h`.

| tskstat | State | | tskwait | Waiting for |
|--------:|------|-|--------:|--------------|
| 1 | `TTS_RUN` | | 1 | `TTW_SLP` (slp_tsk) |
| 2 | `TTS_RDY` | | 2 | `TTW_DLY` (dly_tsk) |
| 4 | `TTS_WAI` | | 4 | `TTW_SEM` |
| 16 | `TTS_DMT` | | 0x20 | `TTW_RDTQ` |
| | | | 0x200 | `TTW_RMBF` |

### 3.2 Registers of a stopped task

The registers of a task that is not running are in the `pt_regs` frame on that task's kernel stack.
`tsk[].kern_esp` is its address, so it can be displayed as a struct
([interrupt.md §11](interrupt.md#11-context-switch)).

```
(gdb) print *(struct pt_regs *)tsk[3].kern_esp
$3 = {es = 35, ds = 35, edi = 0, esi = 0, ebp = 44196, ebx = 0, edx = 0, ecx = 0, eax = 0,
      eip = 26880, cs = 27, eflags = 518, esp = 44168, ss = 35}
(gdb) info symbol ((struct pt_regs *)tsk[3].kern_esp)->eip
call_kernel + 29 in section .user_text
```

- `eip` is the instruction the task will execute next, `esp` is the user stack, and `eax` is the value that will become the system call's return value
- A waiting task's `eip` usually points right after the `int $0x99` in `call_kernel` (lib.c).
  This is because it entered the wait inside a system call
- `cs = 27` (0x1B) and `ds = ss = 35` (0x23) are user selectors, and `eflags = 518` (0x206) has IF (0x200) set to 1

### 3.3 Commonly used breakpoints

| Location | When it stops |
|------|----------|
| `main` / `ap_main` | CPU 0 / CPU 1 entered C |
| `first_task`, `usr_main`, `second_task`, `kbd_task` | Each task ran for the first time |
| `switch_task` | Kernel exit (on every interrupt and system call). Very frequent |
| `schedule` | When there is a switch request and a task is re-chosen |
| `syscall_dispatch` | On every system call. Look at the function code with `print fncd` |
| `key_intr` | A key was pressed (also when released) |
| `release_wait` | A wait is released. `print tskid`, `print ercd` |
| `c_intr_fault` | A #GP / #PF occurred |

Making it conditional lets you stop only for a specific task.
The following example stops where a key is pressed and Task 4's wait is released, and looks at where it was called from.

```
(gdb) break release_wait if tskid == 4
(gdb) continue
        (press a on the QEMU screen)
Thread 1 hit Breakpoint 2, release_wait (tskid=4, ercd=0) at sched.c:81
(gdb) bt
#0  release_wait (tskid=4, ercd=0) at sched.c:81
#1  0x00004d6b in sys_ipsnd_dtq (dtqid=2, data=97) at sys_dtq.c:61
#2  0x00004020 in key_intr () at keyboard.c:94
#3  0x00003bc7 in c_intr_irq1 () at interrupt.c:259
#4  0x0000379c in intr_irq1 () at intr.s:102
```

From CPU 0's keyboard interrupt (`intr_irq1`), it sends `'a'` (97) to data queue 2
and wakes the waiting Task 4 ([demo.md §3.3](demo.md#33-flow-of-key-input)).
Similarly, `break schedule if cpu == 1` stops only when CPU 1 re-chooses a task.

---

## 4. QEMU monitor

Even without GDB, you can look at the CPUs and memory from the QEMU monitor.
With `./run.sh -g` (GTK window), Ctrl+Alt+2 switches to the monitor (Ctrl+Alt+1 goes back to the screen).

| Command | Contents |
|---------|------|
| `info registers` | The current CPU's registers. `CPL=3` means Ring 3, `CR0=80000011` means paging enabled |
| `cpu 1` | Make CPU 1 the target of subsequent commands |
| `info tlb` | Page table contents (below) |
| `xp /4wx 0x2e000` | Display 4 words of physical memory (look up addresses with `nm i386/_kernel`) |
| `sendkey h` | Send a key |

`info tlb` displays the mapped pages one per line. The ones with `U` are user pages
([boot.md §6](boot.md#6-paging)).

```
0000000000005000: 0000000000005000 ----A---W      kernel (.rodata)
0000000000006000: 0000000000006000 ---DA--UW      user (__user_start)
0000000000018000: 0000000000018000 ---DA---W      kernel (.bss)
00000000000b8000: 00000000000b8000 ---DA---W      VGA
00000000fee00000: 00000000fee00000 ---DAC--W      Local APIC (C = cache disabled)
```

---

## 5. Interrupt log

```bash
./run.sh -d       # record interrupts and exceptions in qemu.log
```

With QEMU's `-d int`, each interrupt and exception the CPU receives is recorded one by one.
`v=` is the vector, `cpl=` is the privilege level at that time, and `IP=` is where it was interrupted.

```
 v=99 e=0000 i=1 cpl=3 IP=001b:000068fe ...   system call from Ring 3 (int $0x99)
 v=80 e=0000 i=0 cpl=3 IP=001b:000065a9 ...   PIT interrupt received in Ring 3
 v=0e e=0005 i=0 cpl=3 ...                    #PF (vector 14), error code 5
```

When it stops without displaying anything, first look for the last exception in this log.
For example, a #GP with `IP=0008:...` and `SP=0010:00000000` means the kernel is switching to a frame with ESP = 0.
The scheduler may be choosing a task that has not been created yet.

---

## Related documents

- [demo.md](demo.md) — The demo's tasks and screen
- [kernel.md](kernel.md) — TCB and task states
- [interrupt.md](interrupt.md) — pt_regs frame and exceptions
- [smp.md](smp.md) — The two CPUs and the kernel lock

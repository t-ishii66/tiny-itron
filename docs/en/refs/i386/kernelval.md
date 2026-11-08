# kernelval.c / kernelval.h

Target files: `i386/kernelval.c`, `i386/kernelval.h`

## Overview

A module that gathers and defines the global kernel variables of the i386 layer.
It provides the process table, per-CPU current task information, CPU state, and timer-related variables.

These variables are referenced from multiple modules (`proc.c`, `interrupt.c`, `syscall.c`, `smp.c`,
`intr.s`, etc.). `kernelval.h` provides the `extern` declarations, and
`kernelval.c` defines the actual variables.

## Constants and Macros

### MAX_CPU (kernelval.h)

| Constant | Value | Description |
|------|------|------|
| `MAX_CPU` | 2 | Maximum number of supported CPUs |

Used as the size of per-CPU arrays (`current_proc[MAX_CPU]`, `c_tskid[MAX_CPU]`,
`timer_return[MAX_CPU]`, `clock_tick[MAX_CPU]`, `lost_tick[MAX_CPU]`).

## Structures and Types

None (proc_t is defined in `proc.h`).

## Global Variables

### cpu_num

```c
int cpu_num = 0;
```

**Description:** CPU number. The BSP (Boot Strap Processor) is 0, the AP (Application Processor) is 1.

**Usage:** Used in `main()` to branch between BSP/AP. After the BSP sets `cpu_num = 1`, when the AP reaches `main()` it branches to the AP path.

**Initial value:** 0 (BSP)

**Referenced from:** `main.c` (boot path branch), `run.s` (CPU 1 stack selection)

---

### current_proc

```c
proc_t* current_proc[MAX_CPU];
```

**Description:** Per-CPU array of pointers to the currently running process.

**Usage:**
- `current_proc[0]`: the `proc_t` structure of the task currently running on CPU 0
- `current_proc[1]`: the `proc_t` structure of the task currently running on CPU 1

Referenced by the interrupt handlers (`save`/`restore` in `intr.s`) to determine where to save registers to and restore them from. Updated by `sched_do_next_tsk()` on a task switch.

**Initial value:** Set by `proc_init()` to the pointers of Task 1 (CPU 0) and Task 2 (CPU 1).

**Referenced from:** `intr.s` (save/restore), `interrupt.c` (stack_adjust), `syscall.c` (writing return values), `proc.c` (initialization)

---

### proc

```c
proc_t proc[MAX_TSKID];
```

**Description:** The process table. An array holding the `proc_t` structures of all tasks.

**Usage:** Accessed using the task ID (1-based) as the index. `proc[1]` = task 1, `proc[2]` = task 2, .... `proc[0]` is normally not used.

**Size:** `MAX_TSKID` = 16 entries (defined in `include/config.h`).

**Referenced from:** `proc.c` (creation/deletion), `interrupt.c` (stack_adjust), others

---

### c_tskid

```c
ID c_tskid[MAX_CPU];
```

**Description:** Per-CPU array of current task IDs.

**Usage:**
- `c_tskid[0]`: ID of the task currently running on CPU 0
- `c_tskid[1]`: ID of the task currently running on CPU 1

Whereas `current_proc[]` holds pointers, this holds task IDs (integers).
Used in the ITRON kernel layer for changing task state (`tsk_stat_change`, etc.).

**Initial value:** Set by `proc_init()` to `c_tskid[0] = 1`, `c_tskid[1] = 2`.

**Referenced from:** `proc.c` (initialization), kernel layer (scheduler)

---

### cpu_stat

```c
extern int cpu_stat;
```

**Description:** CPU lock state. `CPU_LOCK` (locked) or `CPU_UNLOCK` (unlocked).

**Usage:** Used for managing the state of `cpu_lock()` / `cpu_unlock()`.

**Referenced from:** Kernel layer

**Notes:** `kernelval.c` has only an `extern` declaration. The actual variable is defined in the kernel layer.

---

### dispatch_stat

```c
extern int dispatch_stat;
```

**Description:** Enabled/disabled state of dispatching (task switching). `DISPATCH_ENABLE` (enabled) or `DISPATCH_DISABLE` (disabled).

**Usage:** Suppresses task switching while dispatching is disabled.

**Referenced from:** Kernel layer

**Notes:** `kernelval.c` has only an `extern` declaration. The actual variable is defined in the kernel layer.

---

### timer_return

```c
int timer_return[MAX_CPU];
```

**Description:** Per-CPU timer interrupt suppression flag.

**Usage:**
- Set to 1: skip timer interrupt processing (prevents reentry during IRQ processing)
- Set to 0: perform normal timer interrupt processing

Set to 1 by `irq_enter()` and restored to 0 by `irq_exit()`.

**Initial value:** Initialized to 0 for all CPUs by `proc_init()`.

**Referenced from:** `interrupt.c` (irq_enter/irq_exit), `timer.c` (timer_intr)

---

### clock_tick

```c
unsigned long clock_tick[MAX_CPU];
```

**Description:** Per-CPU tick counter. Incremented on every timer interrupt.

**Usage:** Tracking elapsed system time. Updated by `timer_intr()`.

**Initial value:** Initialized to 0 for all CPUs by `proc_init()`.

**Referenced from:** `timer.c` (timer_intr)

---

### lost_tick

```c
unsigned long lost_tick[MAX_CPU];
```

**Description:** Per-CPU lost tick counter. Records the number of ticks during periods when timer interrupts were suppressed.

**Usage:** Counts timer interrupts suppressed by the `timer_return` flag. Used for debugging and system monitoring.

**Initial value:** Initialized to 0 for all CPUs by `proc_init()`.

**Referenced from:** `timer.c` (timer_intr)

## Function Reference

None (a module containing only variable definitions).

## Supplementary Notes

### Relationship Between Definition Locations and extern Declarations

| Variable | Defined in | extern declaration |
|------|----------|-------------|
| `cpu_num` | `kernelval.c` | `kernelval.h` |
| `current_proc[]` | `kernelval.c` | `kernelval.h`, `proc.h` |
| `proc[]` | `kernelval.c` | `kernelval.h`, `proc.h` |
| `c_tskid[]` | `kernelval.c` | `kernelval.h` |
| `cpu_stat` | Kernel layer | `kernelval.c` (extern), `kernelval.h` |
| `dispatch_stat` | Kernel layer | `kernelval.c` (extern), `kernelval.h` |
| `timer_return[]` | `kernelval.c` | `kernelval.h` |
| `clock_tick[]` | `kernelval.c` | `kernelval.h` |
| `lost_tick[]` | `kernelval.c` | `kernelval.h` |

### Checking with GDB

```
(gdb) p cpu_num
(gdb) p current_proc[0]
(gdb) p current_proc[1]
(gdb) p *current_proc[0]
(gdb) p c_tskid[0]
(gdb) p c_tskid[1]
(gdb) p clock_tick[0]
(gdb) p clock_tick[1]
(gdb) p timer_return[0]
(gdb) p timer_return[1]
```

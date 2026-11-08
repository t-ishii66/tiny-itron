# tss.c / tss.h / tssP.h

Target files: `i386/tss.c`, `i386/tss.h`, `i386/tssP.h`

## Overview

A module that manages the i386 Task State Segment (TSS).

In this kernel, the TSS is used only for **switching stacks on a Ring 3→Ring 0 transition**.
When an interrupt occurs in Ring 3, the CPU refers to the ESP0/SS0 fields of the TSS and
automatically switches to the kernel stack. On every task switch, `tss_update_esp0()`
updates ESP0 so that it points to each task's per-task kernel stack.

**Hardware task switching (`ljmp`) is not used.** For the first task startup, after loading
the Task Register with `ltr`, it transitions to Ring 3 via `proc.kern_esp` → `ret` → `intr_return_restore` →
RESTORE_ALL → `iret`. Subsequent task switches are done by software context switching via the
ESP swap in `intr_leave`.

There is one TSS instance per CPU, for a total of only 2 (`tss0`, `tss1`).
No dummy TSS exists.

## Constants and Macros

### INIT_EFLAGS (tssP.h)

| Constant | Value | Description |
|------|------|------|
| `INIT_EFLAGS` | `0x200` | Initial EFLAGS value. IF=1 (interrupts enabled). Used in `proc_create()` |

**Note:** `INIT_EFLAGS` is defined in tssP.h, but it is not used in `tss_init()`.
The register fields of the TSS (eip, eflags, cs, etc.) are all unused, so they remain zero.
This constant is used by `proc_create()` when it builds the fake frame on the per-task kernel stack.

## Structures and Types

### tss_t (Task State Segment)

```c
typedef struct tss {
    unsigned short  prev_link;      /* selector of the previous task */
    unsigned short  dummy0;
    unsigned long   esp0;           /* Ring 0 stack pointer ★used */
    unsigned short  ss0;            /* Ring 0 stack segment ★used */
    unsigned short  dummy1;
    unsigned long   esp1;           /* Ring 1 stack pointer (unused) */
    unsigned short  ss1;
    unsigned short  dummy2;
    unsigned long   esp2;           /* Ring 2 stack pointer (unused) */
    unsigned short  ss2;
    unsigned short  dummy3;
    unsigned long   cr3;            /* page directory base (unused) */
    unsigned long   eip;            /* instruction pointer (unused) */
    unsigned long   eflags;         /* flags register (unused) */
    unsigned long   eax;            /* (unused) */
    unsigned long   ecx;
    unsigned long   edx;
    unsigned long   ebx;
    unsigned long   esp;            /* (unused) */
    unsigned long   ebp;
    unsigned long   esi;
    unsigned long   edi;
    unsigned short  es;             /* (unused) */
    unsigned short  dummy4;
    unsigned short  cs;             /* (unused) */
    unsigned short  dummy5;
    unsigned short  ss;             /* (unused) */
    unsigned short  dummy6;
    unsigned short  ds;             /* (unused) */
    unsigned short  dummy7;
    unsigned short  fs;
    unsigned short  dummy8;
    unsigned short  gs;
    unsigned short  dummy9;
    unsigned short  ldt;
    unsigned short  dummy10;
    unsigned short  t;              /* debug trap flag */
    unsigned short  io_base;        /* I/O map base address */
} tss_t;
```

**Size:** 104 bytes (Intel i386 TSS specification)

**Fields actually used:** only `esp0` and `ss0`.
The other fields (eip, eflags, cs, ds, esp, etc.) are for hardware task switching, but
since this kernel does not use `ljmp`, they are all unused (left as zero).

The `dummy*` fields are padding to align the 16-bit segment registers to 32-bit boundaries.

## Global Variables

### tss0, tss1

```c
tss_t tss0, tss1;  /* defined in tss.c */
```

Per-CPU TSS instances. `tss0` is for CPU 0, `tss1` is for CPU 1.

- Initialized by `tss_init()` (setting esp0, ss0 + registering in the GDT)
- `start_first_task()` loads tss0 into the Task Register with `ltr(SEL_TSS0)`
- `start_second_task()` loads tss1 into the Task Register with `ltr(SEL_TSS1)`
- From then on, esp0 is updated by `tss_update_esp0()` on every task switch

**Note:** `tss0`, `tss1` are not `static`; they have external linkage.
They are declared in `tss.h` as `extern tss_t tss0, tss1;`.

## Function Reference

### tss_init

```c
void tss_init(void)
```

**Summary:** Zero-clears the 2 TSSes, sets esp0/ss0, and registers them in the GDT.

**Processing:**

1. Zero-clear `tss0` and `tss1`, 104 bytes each
2. CPU 0 (tss0):
   - `esp0 = proc[1].kern_stack_top` (kernel stack top of Task 1)
   - `ss0 = SEL_K32_S` (0x30, kernel stack segment)
3. CPU 1 (tss1):
   - `esp0 = proc[2].kern_stack_top` (kernel stack top of Task 2)
   - `ss0 = SEL_K32_S`
4. Register the TSS descriptors in the GDT:
   - `SEL_TSS0` (0x38): TSS descriptor for tss0 (type ST_TSS = 0x89)
   - `SEL_TSS1` (0x40): TSS descriptor for tss1

**Caller:** `main()` (BSP path, after `proc_init()`)

**Precondition:** `proc_init()` must have been called first (`proc[1].kern_stack_top` and
`proc[2].kern_stack_top` must already be set).

**Notes:**
- Register fields such as eip, eflags, cs, ds, ss, esp are not set (left as zero).
  They are unnecessary because hardware task switching is not used
- GDT entries 0x48 and 0x50 (slots used for dummy TSSes in the old architecture) are unused

---

### tss_update_esp0

```c
void tss_update_esp0(int cpu, unsigned long esp0)
```

**Summary:** Updates TSS.esp0 for the specified CPU.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `cpu` | `int` | CPU number (0 or 1) |
| `esp0` | `unsigned long` | New esp0 value (the task's `kern_stack_top`) |

**Return value:** None (`void`)

**Processing:**
```c
if (cpu == 0)
    tss0.esp0 = esp0;
else
    tss1.esp0 = esp0;
```

**Caller:** `intr_leave` (intr.s) — sets the new task's `kern_stack_top` on a task switch

**Purpose:** On a Ring 3→Ring 0 interrupt, the CPU refers to TSS.esp0 to switch to the kernel stack.
So that the correct task's kernel stack is used at the next interrupt after a task switch,
`intr_leave` calls this function every time.

## Supplementary Notes

### The Role of the TSS (in This Kernel)

```
On a Ring 3 → Ring 0 transition:
  CPU reads TSS.esp0 and automatically switches ESP
  CPU reads TSS.ss0 and automatically switches SS

Within Ring 0:
  The TSS is not referenced (software context switching)
```

The register fields of the TSS (eip, eflags, cs, etc.) are for hardware task switching (`ljmp`), but
this kernel does not use them.

### Relationship Between the TSS and the GDT

| GDT selector | Value | Contents |
|-------------|------|------|
| `SEL_TSS0` | `0x38` | TSS descriptor for CPU 0 |
| `SEL_TSS1` | `0x40` | TSS descriptor for CPU 1 |

**Differences from the old architecture:**
- Old: 4 TSSes (tss0, tss1, tss_dummy0, tss_dummy1) + hardware task switching via `ljmp`
- Current: only 2 TSSes (tss0, tss1). The Task Register is loaded with `ltr`, and after that only esp0 is updated dynamically

### Use of the TSS in the Boot Sequence

```
main() (CPU 0):
  tss_init()                           ← initialize tss0/tss1, register in GDT
  ...
  start_first_task()                   ← klib.s
    cltr(SEL_TSS0)                     ← load tss0 into the Task Register with ltr
    movl current_proc, %ebx
    movl (%ebx), %esp                  ← load Task 1's kern_esp into ESP
    ret → intr_return_restore          ← RESTORE_ALL → iret to Ring 3

smp_ap_init() (CPU 1):
  start_second_task()                  ← klib.s
    cltr(SEL_TSS1)                     ← load tss1 into the Task Register with ltr
    movl current_proc+4, %ebx
    movl (%ebx), %esp                  ← load Task 2's kern_esp into ESP
    ret → intr_return_restore          ← RESTORE_ALL → iret to Ring 3
```

`ltr` only loads a TSS selector into the Task Register; it does not switch registers.
The actual transition to Ring 3 is done by `RESTORE_ALL` + `iret`.

### esp0 Update Flow on a Task Switch

```
1. Timer interrupt occurs
   CPU: TSS.esp0 → kernel stack (current task)
   ↓
2. SAVE_ALL (save the current task's registers)
   ↓
3. intr_leave (task switch)
   ESP = new task's kern_esp
   tss_update_esp0(cpu, new task's kern_stack_top)  ★updated here
   ↓
4. RESTORE_ALL → iret (to the new task)
   ↓
5. Next interrupt occurs
   CPU: TSS.esp0 → kernel stack (new task) ← the value updated in Step 3 is used
```

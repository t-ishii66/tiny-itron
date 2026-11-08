# proc.c / proc.h / procP.h

Target files: `i386/proc.c`, `i386/proc.h`, `i386/procP.h`

## Overview

The process (task) management module of the i386 layer. It manages the process structure (`proc_t`),
creates and deletes tasks, and builds the initial frame on the per-task kernel stack.

Whereas the ITRON kernel layer (`kernel/`) manages task states (`TTS_RUN`, `TTS_RDY`, etc.),
this module manages the i386-specific context (kernel stack, CPU affinity).

`proc_t` is a small 16-byte structure, and there is one per task.
Registers are saved and restored in the `pt_regs` frame on the per-task kernel stack,
and task switching is achieved by the ESP swap in `intr_leave`.

## Constants and Macros

### Per-Task Kernel Stack Constants (addr.h)

| Constant | Value | Description |
|------|------|------|
| `KERN_STACK_SIZE` | `4096` | Kernel stack size per task (4KB) |
| `KERN_STACK_BASE` | `0x750000` | Base address of the kernel stack area |

Kernel stack top of task N = `KERN_STACK_BASE + (N + 1) * KERN_STACK_SIZE`.

### Others (proc.h, procP.h)

| Constant | Value | Description |
|------|------|------|
| `INIT_EFLAGS` | `0x00000200` | Initial EFLAGS: IF=1 (interrupts enabled) |
| `PT_REGS_EAX_OFFSET` | `0x20` | Byte offset of the EAX field within pt_regs |

## Structures and Types

### proc_t (Process Structure)

```c
typedef struct proc {
    unsigned long   kern_esp;        /* saved kernel stack pointer */
    unsigned long   kern_stack_top;  /* top of kernel stack (set in TSS.esp0) */
    unsigned long   saved_eflags;    /* for proc_eflags_save/restore */
    int             cpu;             /* CPU affinity (0 or 1) */
} proc_t;
```

**Size:** 16 bytes (4 fields × 4 bytes)

**Field details:**

- `kern_esp`: the kernel stack pointer saved by `intr_leave`. When the task is not running,
  the entire pt_regs frame is saved on this stack. On a task switch, `intr_leave`
  saves it with `movl %esp, (%ebx)` and restores it with `movl (%ebx), %esp`.
- `kern_stack_top`: the topmost address of the kernel stack. The value the CPU reads from
  TSS.esp0 on a Ring 3→Ring 0 transition. Updated on every task switch by `tss_update_esp0()`.
- `saved_eflags`: a temporary area for saving and restoring the IF bit during task exception handling.
- `cpu`: CPU affinity. 0 = CPU 0 (BSP), 1 = CPU 1 (AP).
  `sched_do_next_tsk()` filters by this value.

### struct pt_regs (Register Frame)

```c
struct pt_regs {
    unsigned long es;       /* 0x00: SAVE_ALL */
    unsigned long ds;       /* 0x04: SAVE_ALL */
    unsigned long edi;      /* 0x08: SAVE_ALL */
    unsigned long esi;      /* 0x0C: SAVE_ALL */
    unsigned long ebp;      /* 0x10: SAVE_ALL */
    unsigned long ebx;      /* 0x14: SAVE_ALL */
    unsigned long edx;      /* 0x18: SAVE_ALL */
    unsigned long ecx;      /* 0x1C: SAVE_ALL */
    unsigned long eax;      /* 0x20: SAVE_ALL */
    unsigned long eip;      /* 0x24: CPU (interrupt frame) */
    unsigned long cs;       /* 0x28: CPU (interrupt frame) */
    unsigned long eflags;   /* 0x2C: CPU (interrupt frame) */
    unsigned long esp;      /* 0x30: CPU (Ring 3->0 only) */
    unsigned long ss;       /* 0x34: CPU (Ring 3->0 only) */
};
```

**Size:** 56 bytes (14 × 4 bytes)

On a Ring 3→Ring 0 interrupt, the CPU pushes SS, ESP, EFLAGS, CS, EIP,
and then the SAVE_ALL macro pushes EAX, ECX, EDX, EBX, EBP, ESI, EDI, DS, ES.
As a result, the pt_regs frame is built on the kernel stack.

```
          Low address (ESP)
      ┌─────────────────────┐
      │ ES          (0x00)  │  ← SAVE_ALL (pushed last)
      │ DS          (0x04)  │
      │ EDI         (0x08)  │
      │ ESI         (0x0C)  │
      │ EBP         (0x10)  │
      │ EBX         (0x14)  │
      │ EDX         (0x18)  │
      │ ECX         (0x1C)  │
      │ EAX         (0x20)  │  ← SAVE_ALL (pushed first)
      ├─────────────────────┤
      │ EIP         (0x24)  │  ← CPU (interrupt frame)
      │ CS          (0x28)  │
      │ EFLAGS      (0x2C)  │
      │ ESP (user)  (0x30)  │  ← Ring 3→0 only
      │ SS  (user)  (0x34)  │
      └─────────────────────┘
          High address (kern_stack_top)
```

## Global Variables

### current_proc

```c
proc_t* current_proc[MAX_CPU];  /* defined in kernelval.c */
```

Per-CPU pointers to the currently running process.
`current_proc[0]` is CPU 0's current task, and `current_proc[1]` is CPU 1's current task.
`intr_leave` references and updates them on a task switch.

### proc

```c
proc_t proc[MAX_TSKID];  /* defined in kernelval.c */
```

The process table. `MAX_TSKID` (16) entries.
Accessed using the task ID as the index (e.g. `proc[1]` = task 1).

## Function Reference

### proc_init

```c
void proc_init(void)
```

**Summary:** Initializes the process table and creates the initial tasks (Task 1, 2, 5, 6).

**Processing:**

1. Initialize all `proc[]` entries:
   - `kern_esp = 0`
   - `kern_stack_top = KERN_STACK_BASE + (i + 1) * KERN_STACK_SIZE`
   - `saved_eflags = 0`
   - `cpu = 0`
2. Task 1 (`first_task`): CPU 0, priority 15. Also registered in the ITRON layer with `sys_cre_tsk()` + `sys_act_tsk()`. Its state is set to `TTS_RUN`. Set in `current_proc[0]`.
3. Task 2 (`second_task`): CPU 1, priority 15. Created in the same way. Set in `current_proc[1]`.
4. Task 5 (`idle_task`): CPU 0, priority 16 (lowest). `exinf = 5`.
5. Task 6 (`idle_task`): CPU 1, priority 16. `exinf = 6`.
6. Initialization of timer variables: zero-initialize `timer_return[]`, `clock_tick[]`, `lost_tick[]` for all CPUs.

**Caller:** `main()` (BSP path, after `itron_init()`)

**Notes:**
- If `itron_init()` has not been called first, `sys_cre_tsk()` does not work correctly.
- Here only cre_tsk + act_tsk + setting TTS_RUN is done. Actual execution is started by `start_first_task` / `start_second_task`.

---

### proc_create

```c
proc_t* proc_create(ID tskid, T_CTSK* pk_ctsk)
```

**Summary:** Builds the initial frame on the task's per-task kernel stack.

**Return value:** `proc_t*` -- `&proc[tskid]` (pointer to the task's own proc_t).

**Processing:**

When the task is first scheduled, the `ret` in `intr_leave` jumps to `intr_return_restore`,
and it transitions to the task entry point in Ring 3 via `RESTORE_ALL` + `iret`.
For this behavior, the following fake frame is built on the kernel stack:

```
      Low address (kern_esp)
  ┌──────────────────────────────┐
  │ intr_return_restore (ret to) │  ← popped by intr_leave's ret
  ├──────────────────────────────┤
  │ ES  = SEL_U32_D | 3         │  ← pt_regs frame popped
  │ DS  = SEL_U32_D | 3         │     by RESTORE_ALL
  │ EDI = 0                     │
  │ ESI = 0                     │
  │ EBP = 0                     │
  │ EBX = 0                     │
  │ EDX = 0                     │
  │ ECX = 0                     │
  │ EAX = 0                     │
  ├──────────────────────────────┤
  │ EIP = pk_ctsk->task          │  ← CPU interrupt frame
  │ CS  = SEL_U32_C | 3         │     popped by iret
  │ EFLAGS = INIT_EFLAGS (IF=1) │
  │ ESP = user_esp               │
  │ SS  = SEL_U32_S | 3         │
  └──────────────────────────────┘
      High address (kern_stack_top)
```

1. Compute and set `kern_stack_top`
2. Build the CPU interrupt frame (SS, ESP, EFLAGS, CS, EIP)
3. Build the SAVE_ALL frame (EAX..ES set to 0; DS/ES are Ring 3 segments)
4. Push the address of `intr_return_restore` (the return destination used by intr_leave's ret)
5. Save the current SP into `kern_esp`
6. Inherit the CPU affinity from the APIC ID
7. Place the argument and `ext_tsk` on the user stack with `proc_set_tsk_arg()`

**Caller:** `sys_cre_tsk()` (task creation in the ITRON kernel layer)

---

### proc_set_tsk_arg

```c
ER proc_set_tsk_arg(ID tskid, VP_INT arg)
```

**Summary:** Sets the argument and return address on the task's user stack.

**Processing:**

1. Read the ESP slot from the fake interrupt frame on the kernel stack
   (`kern_stack_top - 2 * 4` is the location of ESP)
2. Push `arg` (the argument to the task function) onto the user stack
3. Push the address of `ext_tsk` (the task exit wrapper) onto the user stack
4. Write the updated ESP value back into the fake frame

**Caller:** `proc_create()`

**Notes:**
- `ext_tsk` is a user-space syscall wrapper; when the task function does `return`,
  the task exit processing is called automatically.

---

### proc_delete

```c
ER proc_delete(ID tskid)
```

**Summary:** Frees the process structure.

**Return value:** `ER` -- always `E_OK`.

**Processing:** The current implementation does nothing (`return E_OK`).
Because the kernel stacks are at fixed addresses, they do not need to be freed.

**Caller:** `sys_del_tsk()` (task deletion in the ITRON kernel layer)

---

### proc_eflags_save

```c
void proc_eflags_save(ID tskid)
```

**Summary:** Saves the task's EFLAGS and sets it to the interrupts-disabled state.

**Processing:**

1. Access the pt_regs frame on the kernel stack (`kern_stack_top - sizeof(struct pt_regs)`)
2. If the IF bit (0x200) of EFLAGS is set, save it in `saved_eflags`
3. Clear the IF bit from the EFLAGS in pt_regs

**Caller:** Pre-processing for task exception handling

---

### proc_eflags_restore

```c
void proc_eflags_restore(ID tskid)
```

**Summary:** Restores the saved EFLAGS.

**Processing:** Overwrites the EFLAGS in pt_regs with the value of `saved_eflags`.

**Caller:** Post-processing for task exception handling

---

### proc_set_return_value

```c
void proc_set_return_value(proc_t *p, unsigned long val)
```

**Summary:** Sets the system call return value for a task in the waiting state.

**Processing:**

For a task in the waiting state, kern_esp has been saved by `movl %esp, (%ebx)` in `intr_leave`.
At the kern_esp location is the return address of `call intr_leave`, and directly above it is the pt_regs frame
(`kern_esp + 4` is the start of pt_regs). It writes `val` into the EAX field of pt_regs.

```c
struct pt_regs *regs = (struct pt_regs *)(p->kern_esp + 4);
regs->eax = val;
```

When RESTORE_ALL pops EAX, this value is restored into the task's EAX register.

**Callers:** All syscall implementations that wake up a waiting task and return E_OK / E_DLT / E_TMOUT / E_RLWAI,
such as `sys_sig_sem()`, `sys_psnd_dtq()`, `sys_del_dtq()`, `sched_timeout()`.

## Supplementary Notes

### Determining CPU Affinity

- `proc_init()`: Task 1 = CPU 0, Task 2 = CPU 1, Task 5 = CPU 0, Task 6 = CPU 1 (set explicitly)
- `proc_create()`: reads the APIC ID and inherits the affinity of the creating CPU
- `sched_do_next_tsk()`: filters by comparing `proc[].cpu` with the current CPU

### The Frame Built by proc_create and the Flow of Task Startup

1. `proc_create()` builds a fake pt_regs + return address on the kernel stack
2. `intr_leave` loads `kern_esp` into ESP on a task switch
3. The `ret` in `intr_leave` pops the return address (`intr_return_restore`)
4. `RESTORE_ALL` → `iret` is executed in `intr_return_restore`
5. The CPU pops EIP/CS/EFLAGS/ESP/SS from the fake interrupt frame and transitions to Ring 3
6. The task's entry point starts executing in Ring 3

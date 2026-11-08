# intr.s

Target file: `i386/intr.s`

## Overview

The assembly file at the core of interrupt handling. It is the most important file in the kernel.
It provides the following functions:

1. **SAVE_ALL / RESTORE_ALL macros**: saving and restoring registers when an interrupt occurs. Builds a `pt_regs` frame on the per-task kernel stack
2. **intr_enter**: increments the per-CPU interrupt nesting counter (`k_nest`)
3. **intr_leave**: decrements the nesting counter and, at the outermost level, performs a task switch by swapping ESP
4. **intr_return / intr_return_restore**: the common interrupt return path (RESTORE_ALL + iret)
5. **CPU exception handlers**: divide error, general protection fault, page fault, etc.
6. **IRQ handlers**: external interrupts (IRQ0-15) via the PIC (i8259)
7. **APIC timer handlers**: per-CPU Local APIC timer interrupts
8. **System call handler**: the system call entry via `int 0x99`

All handler stubs are implemented with the same pattern:

```
SAVE_ALL            ← save registers, build the pt_regs frame
call intr_enter     ← k_nest[cpu]++
call c_handler      ← call the C handler
jmp  intr_return    ← intr_leave → RESTORE_ALL → iret
```

## Constants and Macros

### APIC_ID_REG

| Name | Value | Description |
|------|------|------|
| `APIC_ID_REG` | `0xFEE00020` | ID register of the Local APIC (MMIO). The APIC ID is stored in bits [31:24] |

### SAVE_ALL Macro

```asm
.macro SAVE_ALL
    pushl   %eax        # [ESP+0x20]
    pushl   %ecx        # [ESP+0x1C]
    pushl   %edx        # [ESP+0x18]
    pushl   %ebx        # [ESP+0x14]
    pushl   %ebp        # [ESP+0x10]
    pushl   %esi        # [ESP+0x0C]
    pushl   %edi        # [ESP+0x08]
    pushl   %ds         # [ESP+0x04]
    pushl   %es         # [ESP+0x00]
    movw    $0x28, %ax  # SEL_K32_D (kernel data segment)
    movw    %ax, %ds
    movw    %ax, %es
.endm
```

**Summary:** Pushes 9 registers (EAX, ECX, EDX, EBX, EBP, ESI, EDI, DS, ES) onto the per-task kernel stack. Together with the 5 (SS, ESP, EFLAGS, CS, EIP) pushed by the CPU on the Ring 3→Ring 0 transition, this completes a 14-dword (56-byte) `pt_regs` frame.

After the pushes complete, DS/ES are reloaded with the kernel data segment (`SEL_K32_D = 0x28`).
The CPU automatically switches CS and SS on the Ring 3→Ring 0 transition, but it does not change DS/ES, so
an explicit reload is required.

### RESTORE_ALL Macro

```asm
.macro RESTORE_ALL
    popl    %es
    popl    %ds
    popl    %edi
    popl    %esi
    popl    %ebp
    popl    %ebx
    popl    %edx
    popl    %ecx
    popl    %eax
.endm
```

**Summary:** Pops the 9 registers in the reverse order of SAVE_ALL. After execution, ESP points to the CPU interrupt frame
(EIP, CS, EFLAGS, ESP, SS), and it can return to Ring 3 with `iret`.

## Global Variables

### k_nest0, k_nest1

```asm
k_nest0:  .long  0
k_nest1:  .long  0
```

**Summary:** Per-CPU interrupt nesting counters. Incremented by `intr_enter` and decremented by `intr_leave`. A task switch is attempted only when the value becomes 0 (when returning from the outermost interrupt).

### gp_error_code

```asm
gp_error_code:  .long 0
```

**Summary:** The error code of the most recent #GP exception. `intr_general` saves it off the stack, and `c_intr_general` uses it for diagnostics.

## External Symbol References

| Symbol | Defined in | Description |
|---------|--------|------|
| `current_proc` | kernelval.c | Per-CPU array of pointers to the currently running process (`proc_t* current_proc[2]`) |
| `sleep_current_proc` | proc.c | Function that puts the current process into the sleep state |
| `ena_tex` | kernel | Enables task exception handling |
| `sched_next_tsk_check` | sched.c | `int sched_next_tsk_check(int apic)` — checks for a switch to the next task. May update `current_proc[apic]` |
| `tss_update_esp0` | tss.c | `void tss_update_esp0(int cpu, unsigned long esp0)` — updates TSS.esp0 |

## pt_regs Frame Layout

After SAVE_ALL completes, the following frame is built on the kernel stack:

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

This is the same layout as `struct pt_regs` (defined in proc.h).

## Routine Reference

### intr_enter

```asm
intr_enter:
    movl    APIC_ID_REG, %eax   # read APIC ID
    shrl    $24, %eax           # bits [31:24] → EAX = 0 or 1
    testl   %eax, %eax
    jnz     1f
    incl    k_nest0             # CPU 0: k_nest0++
    ret
1:
    incl    k_nest1             # CPU 1: k_nest1++
    ret
```

**Summary:** Determines the CPU from the APIC ID and increments the corresponding `k_nest` counter.

**Callers:** All handler stubs (immediately after SAVE_ALL)

---

### intr_leave

**Summary:** Decrements the nesting counter and performs a task switch at the outermost level (k_nest == 0).
It is the most important routine in interrupt handling and is the core of task switching.

**Processing (CPU 0 path; CPU 1 uses the same logic):**

```asm
intr_leave_cpu0:
    decl    k_nest0             # k_nest0--
    jnz     intr_leave_done     # still nested → no task switch

    # Step 1: save the current ESP into the running task's proc_t
    movl    current_proc, %ebx      # EBX = current_proc[0]
    movl    %esp, (%ebx)            # current_proc[0]->kern_esp = ESP

    # Step 2: ask the scheduler (current_proc[0] may change)
    pushl   $0
    call    sched_next_tsk_check    # int sched_next_tsk_check(0)
    addl    $4, %esp

    # Step 3: load ESP from the (possibly updated) current_proc[0]
    movl    current_proc, %ebx      # reload
    movl    (%ebx), %esp            # ESP = new task's kern_esp ★this is the task switch

    # Step 4: update TSS.esp0 to the new task's kern_stack_top
    pushl   4(%ebx)                 # proc_t.kern_stack_top (offset 4)
    pushl   $0                      # cpu = 0
    call    tss_update_esp0
    addl    $8, %esp

    ret                             # → returns to intr_return_restore
```

**How the task switch works:**

The `movl (%ebx), %esp` in Step 3 is the actual context switch.
At this point ESP comes to point to the new task's kernel stack;
the subsequent RESTORE_ALL pops the new task's pt_regs, and
`iret` returns to Ring 3 with the new task's EIP/CS/EFLAGS/ESP/SS.

The old task's registers remain on the kernel stack pointed to by the ESP saved in Step 1,
and when the old task is rescheduled, the ESP is loaded in Step 3 and it resumes.

**First scheduling of a new task:**

`proc_create()` builds a fake pt_regs frame and
a return address (`intr_return_restore`) on the new task's kernel stack.
The `ret` in `intr_leave` pops this return address,
and it transitions to Ring 3 via `intr_return_restore` → RESTORE_ALL → `iret`.

**When nested:**

When `k_nest` does not become 0 (returning from a nested interrupt), the `ret` at `intr_leave_done`
simply returns to the caller. No task switch is performed.

---

### intr_return / intr_return_restore

```asm
intr_return:
    call    intr_leave          # k_nest--, possible task switch
    # fall through to intr_return_restore

intr_return_restore:
    RESTORE_ALL                 # pop ES,DS,EDI,ESI,EBP,EBX,EDX,ECX,EAX
    iret                        # pop EIP,CS,EFLAGS (and ESP,SS if Ring 3)
```

**Summary:** The common return path for all handler stubs. `intr_leave` performs nesting management and task switching,
RESTORE_ALL restores the registers from the pt_regs frame, and `iret` returns to Ring 3.

`intr_return_restore` is a `.globl` symbol, and `proc_create()` sets it as the return address
in the new task's fake frame.

---

### user_restore

```asm
user_restore:
    addl    $8, %esp    # skip texptn, exinf (8 bytes)
    call    ena_tex     # re-enable task exceptions
    popfl               # restore EFLAGS
    popl    %edi        # restore GPRs (7 of them)
    popl    %esi
    popl    %edx
    popl    %ecx
    popl    %ebx
    popl    %eax
    ret                 # return to the original EIP
```

**Summary:** The return path from a task exception handler. `stack_adjust()` in `interrupt.c` builds the exception handler's
arguments and the saved registers on the user stack, and when the exception handler does `return`, it reaches `user_restore`.

**User stack layout (at user_restore entry):**

```
ESP+0:  texptn     (exception pattern, already consumed by the handler)
ESP+4:  exinf      (extended information, already consumed by the handler)
ESP+8:  EFLAGS     (saved value)
ESP+12: EDI
ESP+16: ESI
ESP+20: EDX
ESP+24: ECX
ESP+28: EBX
ESP+32: EAX
ESP+36: original EIP (address returned to by ret)
```

---

### Exception Handlers

#### Without Error Code (Vectors 0-7, 9, 16)

| Label | Vector | Exception name | Processing |
|--------|--------|--------|------|
| `intr_divide` | 0 | #DE (divide error) | SAVE_ALL → intr_enter → c_intr_divide → intr_return |
| `intr_singlestep` | 1 | #DB (debug) | `iret` only |
| `intr_nmi` | 2 | NMI | `iret` only |
| `intr_breakpoint` | 3 | #BP | `iret` only |
| `intr_overflow` | 4 | #OF | `iret` only |
| `intr_bounds` | 5 | #BR | `iret` only |
| `intr_opcode` | 6 | #UD | `iret` only |
| `intr_copr_not_available` | 7 | #NM | `iret` only |
| `intr_copr_seg_overrun` | 9 | (legacy) | `iret` only |
| `intr_copr_error` | 16 | #MF | `iret` only |

#### With Error Code (Vectors 8, 10-14)

The CPU automatically pushes an error code onto the stack. If the error code is not removed before `iret`,
`iret` interprets the error code as EIP, immediately faulting again → double fault → triple fault.

| Label | Vector | Exception name | Processing |
|--------|--------|--------|------|
| `intr_doublefault` | 8 | #DF | `addl $4, %esp` → `iret` |
| `intr_tss` | 10 | #TS | `addl $4, %esp` → `iret` |
| `intr_segment_not_present` | 11 | #NP | `addl $4, %esp` → `iret` |
| `intr_stack` | 12 | #SS | `addl $4, %esp` → `iret` |
| `intr_general` | 13 | #GP | save error code → `addl $4, %esp` → standard pattern |
| `intr_page` | 14 | #PF | `addl $4, %esp` → standard pattern |

**Details of intr_general:**

```asm
intr_general:
    pushl   %eax                # temporarily save EAX
    movl    4(%esp), %eax       # EAX = error code
    movl    %eax, gp_error_code # save to the global variable
    popl    %eax                # restore EAX
    addl    $4, %esp            # remove the error code
    SAVE_ALL
    call    intr_enter
    call    c_intr_general      # print diagnostics and halt
    jmp     intr_return
```

The error code is saved to the `gp_error_code` global variable and then removed.
Since `c_intr_general` normally halts with hlt, `intr_return` is not reached.

**Details of intr_page:**

It simply discards the error code and then handles it with the standard pattern.
`c_intr_page` reads the fault address directly from the CR2 register.

---

### IRQ Handlers (IRQ 0-15)

All use the same pattern: `SAVE_ALL → call intr_enter → call c_intr_irqN → jmp intr_return`

External interrupts via the PIC (i8259) are delivered only to CPU 0 (BSP).

| Label | IRQ | Interrupt source |
|--------|-----|-------------|
| `intr_irq0` | 0 | PIT timer (~17ms, HZ=60) |
| `intr_irq1` | 1 | Keyboard (i8042) |
| `intr_irq2` | 2 | Cascade (slave PIC) |
| `intr_irq3` | 3 | COM2 |
| `intr_irq4` | 4 | COM1 |
| `intr_irq5` | 5 | LPT2 |
| `intr_irq6` | 6 | Floppy disk controller |
| `intr_irq7` | 7 | LPT1 / spurious |
| `intr_irq8` | 8 | RTC |
| `intr_irq9` | 9 | Redirect (IRQ2) |
| `intr_irq10` | 10 | Reserved |
| `intr_irq11` | 11 | Reserved |
| `intr_irq12` | 12 | PS/2 mouse |
| `intr_irq13` | 13 | FPU exception |
| `intr_irq14` | 14 | Primary IDE |
| `intr_irq15` | 15 | Secondary IDE |

---

### APIC Timer Handlers

| Label | CPU | Description |
|--------|-----|------|
| `intr_smp_timer0` | 0 | CPU 0's Local APIC timer |
| `intr_smp_timer1` | 1 | CPU 1's Local APIC timer |

Both use the same pattern: `SAVE_ALL → call intr_enter → call c_intr_smp_timerN → jmp intr_return`

---

### intr_syscall

```asm
intr_syscall:
    SAVE_ALL                    # save user registers onto the per-task kernel stack
    call    intr_enter          # k_nest[cpu]++
    pushl   %esp                # argument: pt_regs* (ESP points to the pt_regs frame)
    call    c_intr_syscall      # W c_intr_syscall(struct pt_regs *regs)
    addl    $4, %esp            # argument cleanup (cdecl)
    jmp     intr_return         # intr_leave → RESTORE_ALL → iret
```

**Summary:** The system call entry via `int 0x99`.

**Processing:**

1. Save all registers with SAVE_ALL. ESP points to the start of the pt_regs frame
2. Increment k_nest with `intr_enter`
3. Call `c_intr_syscall` with ESP (= a pointer to pt_regs) as the argument
4. `c_intr_syscall` reads the system call number and arguments from the user stack via `regs->esp`,
   and writes the return value to `regs->eax`
5. Via `intr_return` → `intr_leave` → RESTORE_ALL, `regs->eax` is loaded into EAX,
   and `iret` returns the return value to the user task

**Notes:**

- The system call number is placed on the user stack, not passed via the EAX register
  (the `syscall` wrapper in klib.s pushes it before `int $0x99`)
- In the old architecture, it was called by pushing 9 arguments, but now there is only a single pt_regs pointer

## Supplementary Notes

### Handler Stub Pattern

```
              ┌────────────────────────────────────────────┐
              │          Handler Stub Pattern              │
              └────────────────────────────────────────────┘

   Running in Ring 3                Interrupt occurs
          ↓                              ↓
   CPU automatically pushes SS,ESP,EFLAGS,CS,EIP (TSS.esp0 → kernel stack)
          ↓
   ┌─────────────────┐
   │    SAVE_ALL      │  push EAX,ECX,EDX,EBX,EBP,ESI,EDI,DS,ES
   │                  │  reload DS/ES with the kernel segment
   └────────┬────────┘
            ↓
   ┌─────────────────┐
   │   intr_enter     │  k_nest[cpu]++
   └────────┬────────┘
            ↓
   ┌─────────────────┐
   │   C handler      │  c_intr_irq0, c_intr_syscall, etc.
   └────────┬────────┘
            ↓
   ┌─────────────────┐
   │   intr_leave     │  k_nest[cpu]--
   │                  │  if k_nest==0, swap ESP (task switch)
   │                  │  update TSS with tss_update_esp0()
   └────────┬────────┘
            ↓
   ┌─────────────────┐
   │  RESTORE_ALL     │  pop ES,DS,EDI,ESI,EBP,EBX,EDX,ECX,EAX
   └────────┬────────┘
            ↓
   ┌─────────────────┐
   │     iret         │  pop EIP,CS,EFLAGS,ESP,SS → return to Ring 3
   └─────────────────┘
```

### Overall Task Switch Flow

1. A timer interrupt (APIC timer or PIT) occurs
2. SAVE_ALL saves all registers of the current task onto the per-task kernel stack
3. `intr_enter` increments k_nest
4. The C handler sets the task switch flag with `sched_next_tsk(apic)`
5. `intr_leave` decrements k_nest → if it becomes 0:
   - Save the current ESP into `current_proc[cpu]->kern_esp`
   - Call `sched_next_tsk_check(cpu)`, and `current_proc[cpu]` is updated to the new task
   - Load the new task's `kern_esp` into ESP → **this is the context switch**
   - Update TSS.esp0 to the new task's `kern_stack_top` with `tss_update_esp0()`
6. RESTORE_ALL pops the registers from the new task's kernel stack
7. `iret` returns to Ring 3 with the new task's EIP/CS/EFLAGS/ESP/SS

### Constraint on Ring 0→Ring 0 Interrupts

When an interrupt occurs in Ring 0, the CPU does **not** push SS/ESP.
As a result, the pt_regs frame becomes 12 dwords (48 bytes), which is inconsistent with the 14-dword frame
that RESTORE_ALL + `iret` expect.

This kernel avoids this problem by design, by not allowing interrupts in Ring 0:
- No handler stub calls `sti`
- `csti()` is not used inside C handlers either
- When pushing/calling inside `intr_leave`, k_nest remains > 0, so it is safe thanks to the nesting check

### syscall Call Flow (klib.s Side)

```
User task:
  cre_sem(1, &pk_csem)              lib/lib_sem.c
    → syscall(TFN_CRE_SEM, ...)    lib/lib_sem.c (pushes arguments onto the stack)
      → int $0x99                   syscall routine in klib.s

klib.s syscall:
    pushl   %ebp                    # save the caller's EBP
    movl    %esp, %ebp              # establish the stack frame
    int     $0x99                   # software interrupt → intr_syscall
    popl    %ebp                    # restore EBP
    ret                             # return value in EAX

User stack (at the time of int $0x99):
    [user_esp + 0]   saved EBP
    [user_esp + 4]   return address
    [user_esp + 8]   func_code (sysid)
    [user_esp + 12]  arg1
    [user_esp + 16]  arg2
    ...
```

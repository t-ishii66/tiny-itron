# syscall.c

Target file: `i386/syscall.c`

## Overview

The system call dispatcher of the i386 layer. It receives system calls issued from user mode (Ring 3)
with `int 0x99`, and forwards them to `itron_syscall()` in the ITRON kernel layer.

It is called from `intr_syscall` (intr.s) with `struct pt_regs *regs` as the argument.
It reads the system call arguments on the user stack via `regs->esp`, and
writes the return value to `regs->eax`. Because RESTORE_ALL pops `regs->eax` into the EAX register,
the user task receives the return value in EAX.

## Constants and Macros

None.

## Structures and Types

None. It uses `struct pt_regs` (proc.h), which is defined externally.

## External References

| Symbol | Defined in | Description |
|---------|--------|------|
| `kernel_lk` | kernel/sched.c | The Big Kernel Lock. Protects all kernel data structures |
| `itron_syscall` | kernel/syscall.c | The system call dispatcher of the ITRON kernel layer |

## Function Reference

### c_intr_syscall

```c
W c_intr_syscall(struct pt_regs *regs)
```

**Summary:** The C-side entry point for system calls.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `regs` | `struct pt_regs *` | Pointer to the pt_regs frame built by SAVE_ALL (on the kernel stack) |

**Return value:** `W` -- the return value of the system call (an error code or a result).

**Processing:**

1. **Determine the CPU:**
   Read bits [31:24] of the APIC ID register (`0xFEE00020`) and normalize to 0/1.

2. **Read the arguments from the user stack:**
   `regs->esp` is the user stack pointer (the ESP at the time of `int $0x99`).
   Because the `syscall` wrapper in klib.s does `pushl %ebp; movl %esp, %ebp` and then
   issues `int $0x99`, the layout of the user stack is:

   ```
   ustack[0]   saved EBP    (user_esp + 0)
   ustack[1]   return addr  (user_esp + 4)
   ustack[2]   sysid        (user_esp + 8)  ← func_code
   ustack[3]   arg1         (user_esp + 12)
   ustack[4]   arg2         (user_esp + 16)
   ustack[5]   arg3         (user_esp + 20)
   ustack[6]   arg4         (user_esp + 24)
   ustack[7]   arg5         (user_esp + 28)
   ustack[8]   arg6         (user_esp + 32)
   ```

3. **Acquire the Big Kernel Lock:**
   Acquire the spinlock with `smp_lock(&kernel_lk)`.
   All access to kernel data structures is done under this lock.

4. **Forward to the ITRON kernel layer:**
   ```c
   ret = itron_syscall(apic, ustack[2], ustack[3], ustack[4],
                       ustack[5], ustack[6], ustack[7], ustack[8]);
   ```
   Arguments: apic, sysid, arg1, arg2, arg3, arg4, arg5, arg6 (8 in total).

5. **Release the Big Kernel Lock:**
   Release the lock with `smp_unlock(&kernel_lk)`.

6. **Write the return value:**
   Write the return value into the EAX slot of the pt_regs frame with `regs->eax = ret`.
   RESTORE_ALL pops this value into the EAX register, and the user task receives it after `iret`.

**Caller:** `intr_syscall` (intr.s)

## Supplementary Notes

### System Call Flow

```
User task (Ring 3):
  wrapper functions such as lib/lib_tsk.c
    → call syscall(sysid, arg1, arg2, ...) (arguments pushed onto the stack)

klib.s syscall routine:
    pushl   %ebp
    movl    %esp, %ebp
    int     $0x99                   → CPU transitions from Ring 3 to Ring 0
    popl    %ebp
    ret                             ← return value in EAX

intr.s intr_syscall:
    SAVE_ALL                        → build the pt_regs frame
    call    intr_enter              → k_nest[cpu]++
    pushl   %esp                    → push pt_regs* as the argument
    call    c_intr_syscall          → this function
    addl    $4, %esp
    jmp     intr_return             → intr_leave → RESTORE_ALL → iret

c_intr_syscall:
    smp_lock(&kernel_lk)            → acquire the Big Kernel Lock
    itron_syscall(apic, sysid, ...) → processed in the ITRON kernel layer
    smp_unlock(&kernel_lk)          → release the lock
    regs->eax = ret                 → write the return value into the EAX slot of pt_regs
```

### Mechanism for Passing the Return Value

```
pt_regs on the kernel stack:
  ┌─────────────────────┐
  │ ES          (0x00)  │
  │ ...                 │
  │ EAX         (0x20)  │ ← c_intr_syscall writes it with regs->eax = ret
  │ EIP         (0x24)  │
  │ ...                 │
  └─────────────────────┘

RESTORE_ALL:
  popl %es; ...; popl %eax   ← ret is popped from pt_regs into EAX

iret:
  returns to Ring 3 → the return value is in the user task's EAX
```

### Task Switching During a System Call

For system calls in which the calling task blocks, such as `slp_tsk` or `wai_sem`,
`sched_do_next_tsk()` is called inside `itron_syscall()`,
and the flag for `sched_next_tsk_check` is set.
The actual task switch is performed inside `intr_leave` as an ESP swap.

The return value is not written before `sched_do_next_tsk()`; rather,
when the block is released (sig_sem, wup_tsk, etc.), it is written directly into the
waiting task's pt_regs.eax by `proc_set_return_value()`.

### System Call Numbers

The system call numbers (`sysid`) are defined in `include/syscall.h`.
Negative values are defined as TFN_xxx macros (e.g. `TFN_CRE_TSK = -0x05`),
and the wrapper functions in lib/ pass the corresponding number to `syscall()`.

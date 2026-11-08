# klib.s / klib.h

Target files: `i386/klib.s`, `i386/klib.h`

## Overview

The low-level kernel library. A set of assembly routines callable from C. It provides functionality such as I/O port access, interrupt control, register reads, task startup, and issuing system calls. All functions follow the cdecl calling convention.

In the source file klib.s, the functions callable from Ring 3 (`get_cs`, `get_ds`, `get_ss`, `get_esp`, `get_eflags`, `syscall`) are placed in the `.user_text` section by the `.section .user_text` directive. As a result, they are mapped to pages accessible to User via the paging U/S bit, and can be called directly from user tasks in Ring 3. The other functions (I/O port operations, interrupt control, etc.) are placed in the normal `.text` section (Supervisor pages).

## Function Reference

### inb

```c
extern int inb(unsigned long port);
```

```asm
inb:
    pushl  %ebp
    movl   %esp, %ebp
    pushl  %edx
    movl   8(%ebp), %edx
    movl   $0, %eax
    inb    %dx, %al
    popl   %edx
    popl   %ebp
    ret
```

**Summary:** Reads 1 byte from the specified I/O port.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `port` | `unsigned long` | I/O port address to read from (only the lower 16 bits are used) |

**Return value:** The byte value read (lower 8 bits of EAX; upper bits are 0)

**Processing:** Uses the x86 `in` instruction to read 1 byte into AL from the port specified by the DX register.

**Callers:** Keyboard driver, PIC control, video driver, etc.

### inw

```c
extern int inw(unsigned long port);
```

```asm
inw:
    pushl  %ebp
    movl   %esp, %ebp
    pushl  %edx
    movl   8(%ebp), %edx
    movl   $0, %eax
    inw    %dx, %ax
    popl   %edx
    popl   %ebp
    ret
```

**Summary:** Reads 2 bytes (a word) from the specified I/O port.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `port` | `unsigned long` | I/O port address to read from |

**Return value:** The word value read (lower 16 bits of EAX; upper bits are 0)

**Processing:** Uses the x86 `inw` instruction to read 2 bytes into AX from the port specified by the DX register.

**Callers:** NE2000 network driver, etc.

### outb

```c
extern void outb(unsigned long port, unsigned long value);
```

```asm
outb:
    pushl  %ebp
    movl   %esp, %ebp
    pushl  %edx
    movl   8(%ebp), %edx
    movl   12(%ebp), %eax
    andl   $0xffff, %edx
    outb   %al, %dx
    popl   %edx
    popl   %ebp
    ret
```

**Summary:** Writes 1 byte to the specified I/O port.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `port` | `unsigned long` | I/O port address to write to |
| `value` | `unsigned long` | Value to write (only the lower 8 bits are used) |

**Return value:** None

**Processing:** Sets the port address in the lower 16 bits of EDX, and writes the value in the lower 8 bits of EAX with the `outb` instruction.

**Callers:** PIC control, timer setup, keyboard controller, video controller, etc.

**Notes:** The port address is masked to 16 bits with `andl $0xffff, %edx`.

### outw

```c
extern void outw(unsigned long port, unsigned long value);
```

```asm
outw:
    pushl  %ebp
    pushl  %edx
    movl   %esp, %ebp
    movl   8(%ebp), %edx
    movl   12(%ebp), %eax
    outw   %ax, %dx
    popl   %edx
    popl   %ebp
    ret
```

**Summary:** Writes 2 bytes (a word) to the specified I/O port.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `port` | `unsigned long` | I/O port address to write to |
| `value` | `unsigned long` | Value to write (only the lower 16 bits are used) |

**Return value:** None

**Processing:** Writes the value of AX to the port specified by DX with the `outw` instruction.

**Callers:** NE2000 network driver, etc.

**Notes:** The order in which the stack frame is built differs from `inb`/`outb` (because `pushl %edx` is done after `pushl %ebp`, and then `movl %esp, %ebp`, the argument offsets may differ). In practice, the offset calculation works correctly.

### cxchg

```c
extern int cxchg(unsigned long *ptr, unsigned long value);
```

```asm
cxchg:
    pushl  %ebp
    movl   %esp, %ebp
    push   %ebx
    movl   8(%ebp), %ebx
    movl   12(%ebp), %eax
    xchgl  (%ebx), %eax
    popl   %ebx
    popl   %ebp
    ret
```

**Summary:** Atomic exchange instruction. Atomically exchanges the value at the specified memory address with the argument value. Used to implement spinlocks.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `ptr` | `unsigned long *` | Memory address to exchange |
| `value` | `unsigned long` | New value to exchange in |

**Return value:** The value in memory before the exchange (EAX)

**Processing:** Uses the x86 `xchgl` instruction. Because `xchgl` implicitly carries the LOCK prefix, atomicity is guaranteed even in a multiprocessor environment.

**Callers:** `smp_lock()`, `smp_unlock()` (spinlock implementation)

**Notes:** Because `xchgl` can be executed even in Ring 3 (user mode), a spinlock that does not depend on `cli`/`sti` can be realized.

### ccli

```c
extern void ccli(void);
```

```asm
ccli:
    cli
    ret
```

**Summary:** Disables interrupts (clears the IF bit of EFLAGS).

**Arguments:** None

**Return value:** None

**Processing:** Executes the x86 `cli` (Clear Interrupt Flag) instruction.

**Callers:** Places in the kernel where interrupts need to be disabled (inside syscall handlers, initialization processing, etc.)

**Notes:** `cli` is a privileged instruction and can only be executed in Ring 0. Calling it from Ring 3 (user mode) raises a general protection fault (#GP).

### csti

```c
extern void csti(void);
```

```asm
csti:
    sti
    ret
```

**Summary:** Enables interrupts (sets the IF bit of EFLAGS).

**Arguments:** None

**Return value:** None

**Processing:** Executes the x86 `sti` (Set Interrupt Flag) instruction.

**Callers:** Places in the kernel where interrupts need to be enabled

**Notes:** `sti` is a privileged instruction and can only be executed in Ring 0. Calling it from Ring 3 (user mode) raises a general protection fault (#GP). Do not call `csti()` directly inside `main()`. Interrupts are enabled by `start_first_task()` / `start_second_task()` loading the EFLAGS (IF=1) of the fake pt_regs frame via `RESTORE_ALL` + `iret`.

### cltr

```c
extern void cltr(unsigned long selector);
```

```asm
cltr:
    push   %ebp
    movl   %esp, %ebp
    movl   8(%ebp), %eax
    ltr    %ax
    popl   %ebp
    ret
```

**Summary:** Loads a selector into the task register (TR).

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `selector` | `unsigned long` | Selector of the TSS segment to load (only the lower 16 bits are used) |

**Return value:** None

**Processing:** Uses the x86 `ltr` (Load Task Register) instruction to load the selector into the task register.

**Callers:** At kernel initialization (after TSS setup)

**Notes:** `ltr` is a privileged instruction and can only be executed in Ring 0. The TSS segment must already be registered in the GDT.

### cwait

```c
extern void cwait(void);
```

```asm
cwait:
    wait
    ret
```

**Summary:** Waits for the FPU (floating-point unit) to finish processing.

**Arguments:** None

**Return value:** None

**Processing:** Executes the x86 `wait` (FWAIT) instruction. If there is a pending FPU exception, the exception is raised.

**Callers:** (unused in the current kernel)

### get_cs

```c
extern short get_cs(void);
```

```asm
get_cs:
    xorl  %eax, %eax
    mov   %cs, %ax
    ret
```

**Summary:** Returns the value of the current CS (code segment) register.

**Arguments:** None

**Return value:** Value of the CS register (16 bits)

**Processing:** Copies the value of the CS register into the lower 16 bits of EAX and returns it.

**Callers:** For debugging and diagnostics

**Section:** `.user_text` -- Since it contains no privileged instructions, it can be called from user tasks in Ring 3.

### get_ds

```c
extern short get_ds(void);
```

```asm
get_ds:
    xorl  %eax, %eax
    mov   %ds, %ax
    ret
```

**Summary:** Returns the value of the current DS (data segment) register.

**Arguments:** None

**Return value:** Value of the DS register (16 bits)

**Processing:** Copies the value of the DS register into the lower 16 bits of EAX and returns it.

**Callers:** For debugging and diagnostics

**Section:** `.user_text` -- Since it contains no privileged instructions, it can be called from user tasks in Ring 3.

### get_ss

```c
extern short get_ss(void);
```

```asm
get_ss:
    xorl  %eax, %eax
    mov   %ss, %ax
    ret
```

**Summary:** Returns the value of the current SS (stack segment) register.

**Arguments:** None

**Return value:** Value of the SS register (16 bits)

**Processing:** Copies the value of the SS register into the lower 16 bits of EAX and returns it.

**Callers:** For debugging and diagnostics

**Section:** `.user_text` -- Since it contains no privileged instructions, it can be called from user tasks in Ring 3.

### get_esp

```c
extern long get_esp(void);
```

```asm
get_esp:
    xorl  %eax, %eax
    movl  %esp, %eax
    ret
```

**Summary:** Returns the value of the current ESP (stack pointer) register.

**Arguments:** None

**Return value:** Value of the ESP register (32 bits)

**Processing:** Copies the value of ESP into EAX and returns it.

**Callers:** For debugging and diagnostics

**Notes:** Because the returned ESP value is the one after the `get_esp` function call, it differs slightly from the caller's actual ESP (because the return address has been pushed onto the stack).

**Section:** `.user_text` -- Since it contains no privileged instructions, it can be called from user tasks in Ring 3.

### get_eflags

```c
extern long get_eflags(void);
```

```asm
get_eflags:
    pushfl
    popl  %eax
    ret
```

**Summary:** Returns the value of the current EFLAGS register.

**Arguments:** None

**Return value:** Value of the EFLAGS register (32 bits)

**Processing:** Pushes EFLAGS onto the stack with `pushfl` and retrieves it into EAX with `popl`.

**Callers:** For debugging and diagnostics (checking the IF bit, etc.)

**Section:** `.user_text` -- Since it contains no privileged instructions, it can be called from user tasks in Ring 3.

### iget_uesp

```c
extern long iget_uesp(void);
```

```asm
iget_uesp:
    xorl  %eax, %eax
    movl  32(%esp), %eax
    ret
```

**Summary:** Reads the user-mode ESP from the interrupt frame.

**Arguments:** None

**Return value:** User-mode ESP value (32 bits)

**Processing:** Reads the user ESP (`32(%esp)`) from the interrupt frame on the current stack and returns it.

**Callers:** Inside interrupt handlers (called from C functions)

**Notes:** The offset on the stack (`32(%esp)`) depends on the calling context after `save`. Depending on when it is called, the correct value may not be obtained.

### iget_ueip

```c
extern long iget_ueip(void);
```

```asm
iget_ueip:
    xorl  %eax, %eax
    movl  (%esp), %eax
    ret
```

**Summary:** Reads the user-mode EIP from the interrupt frame.

**Arguments:** None

**Return value:** User-mode EIP value (32 bits)

**Processing:** Reads the return address on the current stack (`(%esp)`) and returns it.

**Callers:** Inside interrupt handlers

**Notes:** In practice, `(%esp)` is the return address of `iget_ueip` itself, and may not be the user EIP. The stack layout must be considered carefully when using it.

### start_first_task

```c
extern void start_first_task(void);
```

```asm
start_first_task:
    movw    $0x38, %ax          /* SEL_TSS0 */
    ltr     %ax                 /* Load Task Register (no register swap) */
    movl    current_proc, %ebx  /* current_proc[0] = &proc[1] */
    movl    (%ebx), %esp        /* ESP = proc[1].kern_esp */
    ret                         /* -> intr_return_restore -> RESTORE_ALL -> iret */
```

**Summary:** Starts the first user task on CPU 0 (BSP).

**Arguments:** None

**Return value:** Does not return (`ret` jumps to `intr_return_restore` and transitions to Ring 3)

**Processing:**

1. Load `SEL_TSS0` (0x38) into the Task Register with `ltr`. This makes the CPU refer to TSS0's esp0/ss0 on a Ring 3→Ring 0 transition. `ltr` does not switch registers (the contents of the TSS are not loaded)
2. Load `kern_esp` from `current_proc[0]` (= `&proc[1]`) into ESP
3. `ret` pops the return address (`intr_return_restore`) on `kern_esp`, and transitions to Ring 3 via `RESTORE_ALL` + `iret`

**Caller:** `smp_init()` (the final step of BSP initialization)

**Notes:**

- A hardware task switch (`ljmp`) is not used. It is a software transition via `ltr` + ESP load + `ret`
- Because IF=1 is set in the EFLAGS of the fake pt_regs frame built by `proc_create()`, interrupts are enabled when `iret` completes. This is the reason `csti()` must not be called inside `main()`

### start_second_task

```c
extern void start_second_task(void);
```

```asm
start_second_task:
    movw    $0x40, %ax          /* SEL_TSS1 */
    ltr     %ax                 /* Load Task Register */
    movl    current_proc+4, %ebx  /* current_proc[1] = &proc[2] */
    movl    (%ebx), %esp        /* ESP = proc[2].kern_esp */
    ret                         /* -> intr_return_restore -> RESTORE_ALL -> iret */
```

**Summary:** Starts the first user task on CPU 1 (AP).

**Arguments:** None

**Return value:** Does not return (`ret` jumps to `intr_return_restore` and transitions to Ring 3)

**Processing:** The same pattern as `start_first_task()`. Loads `SEL_TSS1` (0x40) into the Task Register, loads the `kern_esp` of `current_proc[1]` (= `&proc[2]`) into ESP, and does `ret`.

**Caller:** `smp_ap_init()` (the final step of AP initialization)

**Notes:** If `second_task()` were called directly in Ring 0, SAVE_ALL would assume a 14-word pt_regs frame premised on a Ring 3→Ring 0 transition, but on Ring 0→Ring 0 SS/ESP are not pushed and the frame is 2 words short, so it must always transition to Ring 3 via `ltr` + `ret` → `iret`.

### syscall

```c
extern int syscall(void);
```

```asm
syscall:
    pushl  %ebp
    movl   %esp, %ebp
    int    $0x99
    popl   %ebp
    ret
```

**Summary:** Issues a system call. Raises the software interrupt `int 0x99` and invokes the kernel's system call handler (`intr_syscall`).

**Arguments:** None (the arguments are set in registers on the user task side beforehand)

**Return value:** Return value of the system call (EAX)

**Processing:**

1. Save EBP
2. Issue `int $0x99`. This calls `intr_syscall`, and the system call arguments set in registers are passed to the kernel
3. After kernel processing completes, it returns with `iret`, and the return value is set in EAX
4. Restore EBP and `ret`

**Callers:** The ITRON API wrapper functions of user tasks (`cre_tsk`, `act_tsk`, `slp_tsk`, etc.)

**Section:** `.user_text` -- Called from user tasks in Ring 3. `int $0x99` is a software interrupt, not a privileged instruction (the IDT DPL is set to 3).

**Notes:** The commented-out `syscall2` is an alternative implementation using `lcall $0x70, $0` (call gate scheme), but currently `int $0x99` (software interrupt scheme) is used.

### syscall2 (Unused)

```asm
syscall2:
    lcall  $0x70, $0
    ret
```

**Summary:** A call-gate-style system call (unused). A system call via the call gate to `SEL_SYSCALL` (0x70).

**Notes:** Currently unused. Replaced by the `int 0x99` scheme.

## Additional Declarations in klib.h

klib.h also includes the following function declarations that have no implementation in `klib.s`:

| Function | Description |
|------|------|
| `jmp_task(void)` | Task jump (unimplemented / in another file) |
| `resume(unsigned long)` | Resume (unimplemented / in another file) |

## Supplementary Notes

### Choosing Between I/O Port Operations

| Function | Data size | Example uses |
|------|-----------|--------|
| `inb` / `outb` | 8 bits | PIC (i8259), timer (8253), keyboard (8042), VGA (6845) |
| `inw` / `outw` | 16 bits | NE2000 network card |

### Interrupt Control Policy

| Function | Privilege level | Usage |
|------|-----------|------|
| `ccli()` / `csti()` | Ring 0 only | Inside syscall handlers, kernel initialization (`cpu_lock`/`cpu_unlock`) |
| `cxchg()` | Both Ring 0/3 | Spinlocks (`smp_lock`/`smp_unlock`) |

Because `cli`/`sti` cannot be used in Ring 3, `cxchg`-based spinlocks are used for mutual exclusion that can be called from user tasks.

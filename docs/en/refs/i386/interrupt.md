# interrupt.c / interrupt.h / interruptP.h

Target files: `i386/interrupt.c`, `i386/interrupt.h`, `i386/interruptP.h`

## Overview

The i386 interrupt management module. It provides initialization of the IDT (Interrupt Descriptor Table),
registration of exception handlers, IRQ handlers, and the system call entry, as well as various
C-level interrupt handlers (`c_intr_*`).

Interrupt vectors are assigned in the following ranges:
- Exceptions (0-15): CPU exceptions (divide error, general protection fault, etc.)
- IRQ0-7 (0x80-0x87): master PIC (8259A)
- IRQ8-15 (0x90-0x97): slave PIC (8259A)
- APIC (0x98): spurious interrupt
- System call (0x99): system calls from user mode
- APIC timer (0x9a, 0x9b): each of CPU 0/CPU 1's own Local APIC timer

## Constants and Macros

### Interrupt Vector Numbers (interrupt.h)

| Constant | Value | Description |
|------|------|------|
| `VECT_IRQ0` | `0x80` | IRQ0 (PIT timer) |
| `VECT_IRQ1` | `0x81` | IRQ1 (keyboard) |
| `VECT_IRQ2` | `0x82` | IRQ2 (cascade) |
| `VECT_IRQ3` | `0x83` | IRQ3 (COM2) |
| `VECT_IRQ4` | `0x84` | IRQ4 (COM1) |
| `VECT_IRQ5` | `0x85` | IRQ5 |
| `VECT_IRQ6` | `0x86` | IRQ6 (FDC) |
| `VECT_IRQ7` | `0x87` | IRQ7 (printer/spurious) |
| `VECT_IRQ8` | `0x90` | IRQ8 (RTC) |
| `VECT_IRQ9` | `0x91` | IRQ9 |
| `VECT_IRQ10` | `0x92` | IRQ10 |
| `VECT_IRQ11` | `0x93` | IRQ11 |
| `VECT_IRQ12` | `0x94` | IRQ12 (PS/2 mouse) |
| `VECT_IRQ13` | `0x95` | IRQ13 (FPU) |
| `VECT_IRQ14` | `0x96` | IRQ14 (IDE primary) |
| `VECT_IRQ15` | `0x97` | IRQ15 (IDE secondary) |
| `VECT_SYSCALL` | `0x99` | System call |

### Definitions in interruptP.h

| Constant | Description |
|------|------|
| `N_INTR_TABLE` | Number of elements in the `intr_table` array (`sizeof(intr_table) / sizeof(struct intr_table)`) |

## Structures and Types

### struct intr_table (interruptP.h)

```c
struct intr_table {
    void        (*func)(void);  /* assembly-side entry point */
    unsigned char   vect;       /* interrupt vector number */
};
```

A structure for a table mapping interrupt handler functions to vector numbers.
It is defined as the `intr_table[]` array in `interruptP.h`.

## Global Variables

### idt (interruptP.h)

```c
gate_t* idt = (gate_t*)AL_IDT;
```

A pointer to the start of the IDT. It is placed at physical address `0x2100`.

### intr_table (interruptP.h)

```c
struct intr_table intr_table[];
```

A table mapping the assembly-side entry functions of the exception handlers (0-15) and IRQ handlers (VECT_IRQ0-VECT_IRQ15)
to their vector numbers.
32 entries in total (16 exceptions + 16 IRQs).

## Function Reference

### idt_init

```c
void idt_init(void)
```

**Summary:** Initializes all 256 IDT entries.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Set the `intr_default` handler as a trap gate (`GT_TRAP`) for all 256 entries
2. Register the exception handlers (0-15) with `setup_trap()`
3. Register the IRQ handlers (VECT_IRQ0-VECT_IRQ15) with `setup_irq()`
4. Register the system call entry (VECT_SYSCALL) with `setup_syscall()`

**Caller:** `all_init()` (`main.c`)

**Notes:**
- The default handler is set as `GT_TRAP` (trap gate). A trap gate does not clear the IF flag.
- The IRQ handlers are registered over it as `GT_INTR` (interrupt gate). An interrupt gate automatically clears IF.

---

### set_idt

```c
void set_idt(short n, unsigned long base, unsigned short sel,
             unsigned char count, unsigned char type)
```

**Summary:** Sets a gate descriptor in the specified IDT entry.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `n` | `short` | Index of the IDT entry (0-255) |
| `base` | `unsigned long` | Address of the handler function |
| `sel` | `unsigned short` | Code segment selector (usually `SEL_K32_C`) |
| `count` | `unsigned char` | Parameter count (usually 0) |
| `type` | `unsigned char` | Gate type (`GT_INTR`, `GT_TRAP`, etc.) |

**Return value:** None (`void`)

**Processing:**

Sets `offset_l`, `offset_h`, `sel`, `count`, `type` for `idt[n]`.
Unlike `set_gate()`, it uses the `idt` pointer directly and uses `n` as-is as the array index.

**Callers:** `idt_init()`, `setup_trap()`, `setup_irq()`, `setup_syscall()`, `smp_init()`

**Notes:** None.

---

### setup_trap

```c
static void setup_trap(void)
```

**Summary:** Registers the handlers for CPU exceptions (vectors 0-15) in the IDT.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Registers the exception handlers in the IDT. Most are `GT_TRAP` (trap gate), but
some are registered as `GT_INTR` (interrupt gate):

| Vector | Handler | Exception | Gate |
|--------|----------|------|--------|
| 0 | `intr_divide` | Divide error (#DE) | GT_INTR |
| 1 | `intr_singlestep` | Debug (#DB) | GT_TRAP |
| 2 | `intr_nmi` | NMI | GT_TRAP |
| 3 | `intr_breakpoint` | Breakpoint (#BP) | GT_TRAP |
| 4 | `intr_overflow` | Overflow (#OF) | GT_TRAP |
| 5 | `intr_bounds` | BOUND range exceeded (#BR) | GT_TRAP |
| 6 | `intr_opcode` | Invalid opcode (#UD) | GT_TRAP |
| 7 | `intr_copr_not_available` | Device not available (#NM) | GT_TRAP |
| 8 | `intr_doublefault` | Double fault (#DF) | GT_TRAP |
| 9 | `intr_copr_seg_overrun` | Coprocessor segment overrun | GT_TRAP |
| 10 | `intr_tss` | Invalid TSS (#TS) | GT_TRAP |
| 11 | `intr_segment_not_present` | Segment not present (#NP) | GT_TRAP |
| 12 | `intr_stack` | Stack segment fault (#SS) | GT_TRAP |
| 13 | `intr_general` | General protection fault (#GP) | GT_INTR |
| 14 | `intr_page` | Page fault (#PF) | GT_INTR |
| 15 | `intr_copr_error` | Coprocessor error (#MF) | GT_TRAP |

**Caller:** `idt_init()`

**Notes:**
- The handler function names (`intr_*`) are entry points defined on the assembly side (`intr.s`). They save the registers with the `SAVE_ALL` macro before calling the C handler (`c_intr_*`).
- Vectors 0, 13, 14 use `GT_INTR` (interrupt gate). Because an interrupt gate automatically sets IF=0 on entry, no nested interrupt occurs while the handler is executing.

---

### setup_irq

```c
static void setup_irq(void)
```

**Summary:** Registers the handlers for IRQ0-15 in the IDT.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Registers the 16 IRQ handlers, from IRQ0 (`VECT_IRQ0` = 0x80) to IRQ15 (`VECT_IRQ15` = 0x97),
as interrupt gates (`GT_INTR`).

**Caller:** `idt_init()`

**Notes:**
- IRQ 0-7 correspond to the master PIC (vectors 0x80-0x87), and IRQ 8-15 to the slave PIC (vectors 0x90-0x97).
- The vector assignment differs from a normal PC/AT (the standard is IRQ0=0x20).

---

### setup_syscall

```c
static void setup_syscall(void)
```

**Summary:** Registers the interrupt gate for system calls in the IDT.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Registers the `intr_syscall` handler at `VECT_SYSCALL` (0x99).
The gate type is `GT_INTR | 0x60`, set to DPL=3 (allowing calls from user mode).

**Caller:** `idt_init()`

**Notes:**
- Unless DPL=3, user tasks in Ring 3 cannot call it with `int 0x99` (a #GP occurs).
- `0x60` is the value that sets `DPL=3` in bits 5-6 of the type field (`3 << 5 = 0x60`).

---

### c_intr_irq0

```c
void c_intr_irq0(void)
```

**Summary:** The C handler for the PIT timer interrupt (IRQ0).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Acquire the Big Kernel Lock with `smp_lock(&kernel_lk)`
2. Call `timer_intr(0, 1)` (CPU 0, tick count 1)
3. Send the PIC EOI with `i8259_reenable()`
4. Release the lock with `smp_unlock(&kernel_lk)`

**Caller:** `intr_irq0` (from the assembly-side entry)

**Notes:** The PIT timer is delivered only to CPU 0 (via the PIC). Holding `kernel_lk` protects `sched_timeout` and kernel data operations inside `timer_intr`.

---

### c_intr_irq1

```c
void c_intr_irq1(void)
```

**Summary:** The C handler for the keyboard interrupt (IRQ1).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Acquire the Big Kernel Lock with `smp_lock(&kernel_lk)`
2. Call `key_intr()` (reads the scan code, converts to ASCII, sends to the DTQ with `ipsnd_dtq`)
3. Send the PIC EOI with `i8259_reenable()`
4. Release the lock with `smp_unlock(&kernel_lk)`

**Caller:** `intr_irq1` (from the assembly-side entry)

**Notes:** IRQ1 is delivered to CPU 0. `sched_next_tsk` inside `ipsnd_dtq` sets `next_tsk_flag` for both CPUs, and kbd_task is woken up by CPU 1's APIC timer interrupt. Holding `kernel_lk` protects the DTQ operations and scheduler operations inside `key_intr`.

---

### c_intr_general

```c
void c_intr_general(void)
```

**Summary:** The C handler for the general protection fault (#GP, vector 13). Outputs diagnostic information and halts.

**Arguments:** None

**Return value:** None (the function does not return; it halts with `hlt`)

**Processing:**

1. Read the APIC ID register (`0xFEE00020`) and determine the CPU number (0 or 1)
2. Get the process structure from `current_proc[apic]`, and compute the address of the pt_regs frame with `kern_stack_top - sizeof(struct pt_regs)`
3. Get the error code from the `gp_error_code` global variable (already saved on the assembly side)
4. Display `gp_error_code`, `regs->eip`, `regs->esp`, `regs->cs`, and the CPU number with `printk`
5. Halt in an `hlt` loop

**Caller:** `intr_general` (from the assembly-side entry)

**Notes:** On entry, `intr_general` saves the error code into `gp_error_code`, then discards the error code on the stack (`addl $4, %esp`), and after that executes `SAVE_ALL`.

---

### c_intr_page

```c
void c_intr_page(void)
```

**Summary:** The C handler for the page fault (#PF, vector 14).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Read the fault address from the CR2 register
2. If the `pf_test_active` flag is set (during a page fault test):
   - Record the fault address in `pf_test_addr`
   - Advance the EIP in the save frame by the instruction length (5 bytes for 0xA1, 2 bytes for 0x8B) to skip it
3. If not `pf_test_active`:
   - Display diagnostic information (fault address, EIP) with `printk` and halt with `hlt`

**Caller:** `intr_page` (from the assembly-side entry)

**Notes:** The page fault test feature is used to verify the paging setup. By setting `pf_test_active = 1` and then performing a memory access, if a fault occurs you can confirm that Supervisor protection is working correctly.

---

### c_intr_irq2 - c_intr_irq5

```c
void c_intr_irq2(void)
void c_intr_irq3(void)
void c_intr_irq4(void)
void c_intr_irq5(void)
```

**Summary:** Handlers for IRQ2-5. They display a message for debugging and send the EOI.

**Arguments:** None

**Return value:** None (`void`)

**Processing:** Display the IRQ number with `printk()` and call `i8259_reenable()`.

**Callers:** Each `intr_irq*` (assembly-side entry)

**Notes:** Not called during normal system operation.

---

### c_intr_irq6

```c
void c_intr_irq6(void)
```

**Summary:** The handler for the floppy disk interrupt (IRQ6).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Display the IRQ6 message with `printk()`
2. Call `fdc_intr()` (FDC interrupt handling)
3. Send the EOI with `i8259_reenable()`

**Caller:** `intr_irq6` (assembly-side entry)

**Notes:** None.

---

### c_intr_irq7

```c
void c_intr_irq7(void)
```

**Summary:** The handler for IRQ7 (printer/spurious interrupt).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Read the PIC's ISR (In-Service Register) (`outb(0x0b)` + `inb`)
2. If bit 7 of the ISR is 0, ignore it as a spurious interrupt (return without EOI)
3. If bit 7 is 1, display `"7"` and call `i8259_reenable()`

**Caller:** `intr_irq7` (assembly-side entry)

**Notes:** Spurious interrupts on IRQ7 occur due to a hardware characteristic of the PIC. The ISR is checked to determine whether it is a genuine interrupt.

---

### c_intr_irq8 - c_intr_irq15

```c
void c_intr_irq8(void)
void c_intr_irq9(void)
void c_intr_irq10(void)
void c_intr_irq11(void)
void c_intr_irq12(void)
void c_intr_irq13(void)
void c_intr_irq14(void)
void c_intr_irq15(void)
```

**Summary:** Handlers for IRQ8-15 (slave PIC). They display a message for debugging and send the EOI.

**Arguments:** None

**Return value:** None (`void`)

**Processing:** Display the IRQ number with `printk()` and call `i8259_reenable()`.

**Callers:** Each `intr_irq*` (assembly-side entry)

**Notes:** The IRQ9 handler outputs `"KEY\n"` (presumably for historical reasons).

---

### c_intr_smp_timer0

```c
void c_intr_smp_timer0(void)
```

**Summary:** The APIC timer interrupt handler for CPU 0.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Sends the APIC EOI with `smp_eoi()`. It does not call the timer processing (`timer_intr`).

**Caller:** `intr_smp_timer0` (assembly-side entry)

**Notes:** Because CPU 0 handles timer interrupts with the PIT (IRQ0), only the EOI is done for the APIC timer. On CPU 0, the APIC timer functions only as a checkpoint for task switching.

---

### c_intr_smp_timer1

```c
void c_intr_smp_timer1(void)
```

**Summary:** The APIC timer interrupt handler for CPU 1.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Send the APIC EOI with `smp_eoi()`

**Caller:** `intr_smp_timer1` (assembly-side entry)

**Notes:** It does not call `timer_intr` / `sched_timeout`. Only CPU 0's PIT (IRQ0) performs the delta decrement of the timeout queue. The APIC timer only provides a trigger for task switching in `intr_leave`.

---

### irq_mask_on

```c
void irq_mask_on(int n)
```

**Summary:** Masks (disables) the specified IRQs.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `n` | `int` | Mask bits. Lower 8 bits = master PIC, upper 8 bits (`n >> 8`) = slave PIC |

**Return value:** None (`void`)

**Processing:**

1. If `n & 0xff` is nonzero, read the master PIC's data port, OR in the specified bits, and set the mask
2. If `(n >> 8) & 0xff` is nonzero, do the same for the slave PIC's data port

**Caller:** `irq_enter()`

**Notes:** Each bit of the bitmask corresponds to an IRQ (bit 0 = IRQ0, bit 1 = IRQ1, ...).

---

### irq_mask_off

```c
void irq_mask_off(int n)
```

**Summary:** Unmasks (enables) the specified IRQs.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `n` | `int` | Unmask bits. Lower 8 bits = master PIC, upper 8 bits = slave PIC |

**Return value:** None (`void`)

**Processing:**

1. If `n & 0xff` is nonzero, read the master PIC's data port, invert the bits, and AND them to clear the mask
2. If `(n >> 8) & 0xff` is nonzero, do the same for the slave PIC's data port

**Caller:** `irq_exit()`

**Notes:** Because the bits of `n` are inverted with XOR before the AND is taken, only the specified bits are cleared.

---

### irq_enter

```c
void irq_enter(void)
```

**Summary:** Pre-processing for an IRQ handler. Temporarily disables timer interrupts.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Get the current CPU index with `get_apic_index()`
2. Set the timer interrupt suppression flag with `timer_return[apic] = 1`
3. Mask IRQ1-7 with `irq_mask_on(0xfffe)` (disables the master PIC IRQs other than IRQ0)

**Caller:** Currently unused. In the old architecture it was used as pre-processing for keyboard IRQ handling.

**Notes:** `0xfffe` masks all master PIC IRQs except bit 0 (IRQ0). The current `intr_irq1` uses the standard interrupt handler pattern (SAVE_ALL → intr_enter → C handler → jmp intr_return) and does not call `irq_enter()`/`irq_exit()`.

---

### irq_exit

```c
void irq_exit(void)
```

**Summary:** Post-processing for an IRQ handler. Re-enables timer interrupts.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. Get the current CPU index with `get_apic_index()`
2. Clear the timer interrupt suppression flag with `timer_return[apic] = 0`
3. Release the mask with `irq_mask_off(0xfffe)`

**Caller:** Currently unused. Used as a pair with `irq_enter()`.

**Notes:** Used as a pair with `irq_enter()`.

---

### stack_adjust

```c
void stack_adjust(W apic, void (*func)(), TEXPTN texptn, VP_INT exinf)
```

**Summary:** Builds the stack frame for a task exception handler.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `apic` | `W` | APIC index (unused; re-obtained with `get_apic_index()`) |
| `func` | `void (*)()` | Exception handler function |
| `texptn` | `TEXPTN` | Task exception pattern |
| `exinf` | `VP_INT` | Extended information |

**Return value:** None (`void`)

**Processing:**

1. Get the CPU index with `get_apic_index()`
2. Get the process structure from `current_proc[idx]`
3. Compute the address of the pt_regs frame with `kern_stack_top - sizeof(struct pt_regs)`
4. Get the user stack pointer from `regs->esp`
5. Push the current register values (EIP, EAX, EBX, ECX, EDX, ESI, EDI, EFLAGS) onto the user stack
6. Push `exinf`, `texptn`, and the address of `user_restore` onto the user stack
7. Update `regs->esp` and `regs->eip` (EIP is set to the address of `func`)

**Caller:** The task exception handling mechanism

**Notes:**
- `user_restore` is an assembly routine that restores the registers when returning from the exception handler.
- The argument `apic` is not used; `get_apic_index()` is called again internally.

---

### sched_next_tsk_check

```c
int sched_next_tsk_check(int apic)
```

**Summary:** Checks whether a task switch is needed, and performs it if so.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `apic` | `int` | CPU index (0 or 1) |

**Return value:** `int` -- 1 if a task switch occurred, otherwise 0.

**Processing:**

1. Check whether `next_tsk_flag[apic]` is nonzero
2. If nonzero, call `sched_do_next_tsk(apic)` to perform scheduling
3. Clear `next_tsk_flag[apic]`
4. Check whether `current_proc[apic]` has changed (whether it differs from the old process)
5. If it has changed, return 1 (the caller performs the context switch)

**Caller:** `intr_leave` (intr.s)

**Notes:**
- The return value of this function determines whether `intr_leave` swaps ESP to another task's per-task kernel stack or returns to the same task.
- `next_tsk_flag` is set by `sched_next_tsk()`.

## Supplementary Notes

### Helper Functions

#### get_apic_index

```c
static int get_apic_index(void)
```

Reads the APIC ID register (`0xFEE00020`) and returns the CPU index (0 or 1).
It takes the upper 8 bits (bit 24-31) of the APIC ID, and returns 1 if it is not 0.

### Interrupt Gate vs. Trap Gate

- Interrupt gate (`GT_INTR` = 0x8e): clears IF in EFLAGS on handler entry (interrupts disabled)
- Trap gate (`GT_TRAP` = 0x8f): does not clear IF

In this kernel, exceptions use trap gates, and hardware IRQs and system calls use interrupt gates.

### IRQ Vector Placement

IRQ0-7 of the master PIC are placed at 0x80-0x87, and IRQ8-15 of the slave PIC at 0x90-0x97.
This differs from the standard PC/AT assignment (0x20-0x2F), but it is a design choice to avoid
collisions with the CPU exceptions (0-31).

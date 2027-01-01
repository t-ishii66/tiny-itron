# Interrupts and Exceptions

This document explains what happens from the moment the CPU receives an interrupt, exception, or system call, through the call of a C function, until it returns to the original processing.
The files covered are `i386/intr.s`, `i386/interrupt.c`, `i386/interrupt.h`, `i386/proc.c`, `i386/keyboard.c`, `kernel/syscall.c`, and `lib/lib.c`.
Which task is chosen (the scheduling rules) is explained in [kernel.md](kernel.md).

---

## 1. Overall flow

Taking the timer interrupt as an example, processing proceeds in the following order.

```
 PIT (timer) ──IRQ 0──▶ PIC ──vector 0x80──▶ CPU
                                               │ looks up IDT[0x80]
                                               ▼
                                   intr_irq0 (intr.s)
                                     SAVE_ALL      push registers onto the stack
                                     call c_intr_irq0   ── interrupt.c
                                                          timer_ticks++
                                                          sched_tick()  count down timed waits
                                                          send EOI to the PIC
                                   intr_return
                                     call switch_task   ── switch tasks if needed (§11)
                                     RESTORE_ALL   restore registers
                                     iret          return to where it was interrupted
```

---

## 2. Vectors

The CPU distinguishes interrupts and exceptions by a number from 0 to 255 (the vector).

| Vector | Source | Entry point in this kernel |
|-------:|--------|----------------------|
| 0-31 | CPU exceptions (reserved by Intel) | 13 (#GP) and 14 (#PF) have their own; the others share a common one |
| 0x80-0x87 | IRQ 0-7 (master PIC) | 0x80 (IRQ 0, PIT), 0x81 (IRQ 1, keyboard) |
| 0x90-0x97 | IRQ 8-15 (slave PIC) | Not used |
| 0x99 | `int $0x99` (system call) | `intr_syscall` |
| 0x9A | APIC timer (both CPUs) | `intr_apic_timer` ([smp.md §4](smp.md#4-apic-timer)) |
| 0xFF | Local APIC spurious interrupt | Common (`intr_unexpected`) |
| Others | — | Common (`intr_unexpected`) |

The IRQ vectors are decided at PIC initialization (§4). 0-31 cannot be used because they overlap the CPU exceptions,
but anywhere from 32 up is fine. 0x80 / 0x90 / 0x99 are fixed values carried over from v0.0.1.

---

## 3. IDT

The IDT (Interrupt Descriptor Table) is a table of "vector number → address where processing starts".
`idt_init()` fills the 256 entries (gates) and tells the CPU its location with the `lidt` instruction.

```
 Gate (8 bytes)
 ┌──────────────┬──────────┬──────┬──────┬───────────────┐
 │ offset[15:0] │ selector │  0   │ type │ offset[31:16] │
 └──────────────┴──────────┴──────┴──────┴───────────────┘
   entry address   0x08         type 0x8E = present | DPL 0 | 32-bit interrupt gate
   (low 16 bits)  (kernel code) type 0xEE = same with DPL 3 (system call only)
```

A gate's DPL is the lowest privilege level that can invoke that vector with an `int` instruction.
Only the system call gate is DPL 3, so that Ring 3 tasks can execute `int $0x99`.
Invoking any other vector with `int` from Ring 3 causes a #GP (§7).
Hardware interrupts and exceptions are accepted regardless of the gate's DPL.

- All gates are "interrupt gates". An interrupt gate sets EFLAGS.IF to 0 when
  entering the entry point. Therefore, no other IRQ interrupts while a handler is running
- First all 256 are filled with `intr_unexpected`, and only the vectors in use are overwritten.
  Even if an unexpected interrupt arrives, it never runs away; it always prints a message and stops

---

## 4. PIC (i8259)

The PIC (Programmable Interrupt Controller) converts device IRQ lines into CPU vectors.
A PC/AT has two of them, and the slave's output goes into the master's IRQ 2.

```
 IRQ 0 (PIT)      ─┐
 IRQ 1 (keyboard) ─┤
   ...            ─┼─▶ master (ports 0x20 / 0x21) ──▶ CPU
 IRQ 2 ◀──────────┘         ▲
                            │
 IRQ 8-15         ───▶ slave (ports 0xA0 / 0xA1)
```

### 4.1 Initialization

`pic_init()` sends four initialization commands (ICW1-4) to the master and the slave, in this order.

| | Master | Slave | Meaning |
|---|---|---|---|
| ICW1 | 0x11 | 0x11 | Start initialization. ICW4 will be sent |
| ICW2 | 0x80 | 0x90 | Vector assigned to IRQ 0 (IRQ 8 for the slave) |
| ICW3 | 0x04 | 0x02 | Master: a slave is on IRQ 2 (bit 2) / Slave: its own number is 2 |
| ICW4 | 0x01 | 0x01 | 8086 mode |

Finally, 0xFF is written to the data ports to mask all IRQs (bit n = 1 stops IRQ n).
QEMU lets all IRQs through after initialization, so this mask is necessary.
Only the IRQs in use are opened with `irq_unmask()`.

### 4.2 EOI

After the PIC hands an IRQ to the CPU, it does not hand over IRQs of the same or lower priority
until it receives an EOI (End Of Interrupt). At the end of its processing, a handler sends an EOI by writing
0x20 to the master's port 0x20.

---

## 5. PIT (i8254)

Channel 0 of the PIT (Programmable Interval Timer) counts from the set value down to 0 with a 1,193,182 Hz clock,
and raises IRQ 0 every time it reaches 0.

```
 set value = 1193182 / HZ = 1193182 / 60 = 19886
 → IRQ 0 occurs 60 times per second (about every 16.7 ms)
```

`pit_init()` writes 0x36 to command port 0x43. 0x36 means
"channel 0, set low byte then high byte, mode 3 (square wave, repeats automatically), binary".
It then writes the set value to data port 0x40, low byte then high byte.

Every time IRQ 0 arrives, `c_intr_irq0()` increments `timer_ticks` by 1, and `sched_tick()`
decrements the remaining time of tasks in timed waits by 1 ([kernel.md §6](kernel.md#6-timed-waits-and-timeouts)).
`print timer_ticks` in GDB shows the number of ticks since boot.

---

## 6. Entry points and SAVE_ALL / RESTORE_ALL

### 6.1 What the CPU pushes

Before jumping to the entry point, the CPU pushes onto the stack the information needed to return to the interrupted processing.
What it pushes depends on the privilege level at the time of the interrupt.

```
 When coming from Ring 3             When coming from Ring 0
 (switches stacks)                   (stays on the same stack)

 ┌──────────┐ high address        ┌──────────┐
 │    SS    │                     │  EFLAGS  │
 │   ESP    │                     │    CS    │
 │  EFLAGS  │                     │   EIP    │ ← ESP
 │    CS    │                     └──────────┘
 │   EIP    │ ← ESP
 └──────────┘
```

When coming from Ring 3, the CPU switches to the kernel stack written in the TSS,
and also pushes the original stack (SS / ESP) there. Some exceptions (#GP, #PF, etc.)
additionally push a one-word error code below EIP.

### 6.2 The frame SAVE_ALL builds

An IRQ entry point first pushes the general-purpose registers and DS / ES with the `SAVE_ALL` macro.
Together with the part the CPU pushed, this takes the shape of `struct pt_regs` (interrupt.h).

```
 ESP+0x00  ES     ┐
 ESP+0x04  DS     │
 ESP+0x08  EDI    │
 ESP+0x0C  ESI    │ pushed by SAVE_ALL
 ESP+0x10  EBP    │
 ESP+0x14  EBX    │
 ESP+0x18  EDX    │
 ESP+0x1C  ECX    │
 ESP+0x20  EAX    ┘
 ESP+0x24  EIP    ┐
 ESP+0x28  CS     │ pushed by the CPU
 ESP+0x2C  EFLAGS ┘
 ESP+0x30  ESP    ┐ only when coming from Ring 3
 ESP+0x34  SS     ┘
```

After that, the kernel data selector (0x10) is loaded into DS / ES. This is so that C code can handle kernel data
even if the interrupted processing was running with user selectors.

When the C processing is done, `RESTORE_ALL` pops them in reverse order, and `iret` pops EIP / CS / EFLAGS
(and also ESP / SS when returning to Ring 3), resuming execution from where it was interrupted.

---

## 7. Exceptions

| Entry point | Vector | What is displayed |
|--------|-------:|-------------|
| `intr_gp` | 13 (#GP) | Error code, EIP, CS |
| `intr_pf` | 14 (#PF) | Faulting address (CR2), error code, EIP, CS |
| `intr_unexpected` | All others | "unexpected interrupt or exception" |

Every exception displays a message and stops the CPU (`cli; hlt`). Since they do not return,
the exception entry points do not use SAVE_ALL / RESTORE_ALL.

- #GP occurs when, for example, an invalid selector is loaded into a segment register, or a privileged instruction is executed from Ring 3.
  The error code often contains the offending selector
- #PF occurs when, with paging enabled, a non-present page or a page without permission is touched
- The common entry point `intr_unexpected` has no way to know which vector it was called through
  (the CPU does not push the vector number). When an exception needs to be distinguished, add a dedicated entry point

Here are example outputs when a Ring 3 task runs into the protection.

| What was executed in Ring 3 | Display | Reason |
|----------------------|------|------|
| `cli` | `#GP error=0 ... cs=1b` | Manipulating the interrupt flag is a privileged instruction (because IOPL = 0) |
| `int $0x80` | `#GP error=402 ... cs=1b` | The DPL of gate 0x80 is 0. Error code 0x402 = vector 0x80 × 8 + 2 (bit 1 = "IDT entry") |
| Reading the kernel variable `run_tskid` | `#PF address=2e2a8 error=5 ... cs=1b` | Kernel pages have the U/S bit 0 ([boot.md §6](boot.md#6-paging)) |
| `return` from a task function | `#PF address=0 error=4 eip=0 cs=1b` | It jumps to return address 0 (§10), but page 0 is not mapped |

The low 3 bits of the #PF error code indicate the cause.

| Bit | When 0 | When 1 |
|-------:|---------|---------|
| 0 (P) | Page not present | Page present but permission violation |
| 1 (W/R) | Read (including instruction fetch) | Write |
| 2 (U/S) | Occurred in Ring 0 | Occurred in Ring 3 |

error=5 (101b) means "a read from Ring 3, page present but permission violation", and
error=4 (100b) means "a read from Ring 3, page not present".

---

## 8. TSS

As described in §6.1, when an interrupt arrives while running in Ring 3, the CPU switches to a kernel stack
before pushing the frame. This is because the user's stack cannot be trusted.
The destination of the switch is written in the TSS (Task State Segment).

```
 Interrupt occurs in Ring 3
   │  The CPU reads the TSS pointed to by the Task Register
   ▼
 SS = tss.ss0 (0x10), ESP = tss.esp0   ← kernel stack from here
   │
   ▼
 push SS, ESP, EFLAGS, CS, EIP and go to the entry point
```

- The TSS is originally a structure (104 bytes) for hardware task switching.
  This kernel does not use that feature, and sets only `esp0` and `ss0`, which the CPU reads
- Since each CPU runs a different task, there is also one TSS per CPU (`tss[2]`)
- `esp0` is "the top of the kernel stack to use the next time an interrupt comes from Ring 3".
  Every time tasks are switched, it is updated to the top of that task's kernel stack (`tss_set_esp0()`)
- Putting a value at least as large as the TSS size into `iomap_base` means "no I/O permission map",
  and `in` / `out` instructions from Ring 3 always cause a #GP

### 8.1 Registering in the GDT

The CPU references the TSS through a descriptor in the GDT. `tss_init(cpu)` writes a descriptor into the GDT slot 0x28 (CPU 0) or
0x30 (CPU 1), and loads that selector into the Task Register with the `ltr` instruction.

```
 base     = &tss[cpu]           limit = 103 (104 bytes - 1)
 access   = 0x89                present | DPL 0 | type 9 (32-bit TSS, not busy)
 flags    = 0                   count the limit in bytes
```

These 2 slots are left empty as 0 in start.s. A descriptor holds the base address split into 3 parts,
but the address of `tss[cpu]` is determined at link time, so it cannot be split up and written in the assembler code.
So it is written at run time by C code.

---

## 9. System calls

### 9.1 Flow

```
 Ring 3: print_at(4, 0, "...", 0x07)                          lib/lib.c
           │  call_kernel(): EAX = function code, EBX-EDI = arguments
           │  int $0x99
           ▼
 Ring 0: intr_syscall                                          intr.s
           │  SAVE_ALL        (the user's EAX-EDI go into pt_regs)
           │  push ESP        (= pass struct pt_regs * as the argument)
           ▼
         c_intr_syscall(regs)                                 interrupt.c
           │  regs->eax = syscall_dispatch(regs->eax, regs->ebx, ...)
           ▼
         syscall_dispatch(fncd, a1..a5)                        kernel/syscall.c
           │  switch (fncd) calls each service's function
           ▼
         intr_return: RESTORE_ALL  (regs->eax goes back into the user's EAX)
                      iret         (to Ring 3)
```

### 9.2 Register convention

| Register | On call | On return |
|---------|-----------|--------|
| EAX | Function code (`TFN_*`) | Return value |
| EBX | Argument 1 | Unchanged |
| ECX | Argument 2 | Unchanged |
| EDX | Argument 3 | Unchanged |
| ESI | Argument 4 | Unchanged |
| EDI | Argument 5 | Unchanged |

- Function codes use the values (negative numbers) of the μITRON 4.0 specification.
  Extended services (screen output, etc.) are -0xE3 and beyond, the same values as v0.0.1 (`include/itron.h`)
- `c_intr_syscall()` writes the return value to the EAX position of the frame (`regs->eax`).
  `RESTORE_ALL` puts it back into EAX, so right after the user-side `int $0x99`, EAX holds the return value
- Since arguments are passed in registers, the kernel never needs to read the user's stack

### 9.3 Dispatch

`syscall_dispatch()` is a `switch` statement on the function code. For unsupported function codes it
returns `E_NOSPT`. Arguments arrive as register values (integers), so
each `case` converts them to the type the service expects (pointers, etc.) before passing them.

---

## 10. Entering Ring 3

The CPU has no "jump to Ring 3" instruction. The way to move from Ring 0 to Ring 3 is
to `iret` from a frame containing Ring 3 selectors.

`start_task(frame)` (intr.s) puts a `pt_regs` frame hand-built by `proc_setup()` (proc.c) into ESP, and
jumps to `intr_resume` (RESTORE_ALL + iret), the latter half of the common return path.
From the CPU's point of view, this is indistinguishable from "returning to a task that was interrupted at the task's entry".

```
 The task's kernel stack                             top (= tss.esp0)
 ┌──────────── ... ──────┬──────────────────────────────┐
 │    (grows downward)   │ pt_regs                      │
 └──────────── ... ──────┴──────────────────────────────┘
                         ^ frame
   es, ds   = 0x23       (user data)
   eip      = task entry
   cs       = 0x1B       (user code, RPL 3 → iret drops to Ring 3)
   eflags   = 0x202      (IF = 1: accept interrupts from the moment it enters Ring 3)
   esp, ss  = top of the user stack, 0x23
```

The frame is placed at the top of the kernel stack. This way, when the task is interrupted in Ring 3,
the CPU and SAVE_ALL build the next frame in exactly the same position.

On the user stack, a "return address" and the argument `exinf` are pushed in the same shape as right after a C function is called.
The return address is 0. Returning from a task function is not expected (`ext_tsk` is not implemented).
If it does return, it tries to fetch an instruction from the unmapped page 0 and causes a #PF, and the kernel displays it and stops (§7).

---

## 11. Context switch

### 11.1 Mechanism

There is only one place where tasks are switched: `intr_return`, the exit of all interrupts and system calls.

```
 intr_return:
	pushl	%esp			# argument = the current task's frame
	call	switch_task		# EAX = frame to resume
	movl	%eax, %esp		# ← here the stack becomes another task's
 intr_resume:
	RESTORE_ALL
	iret
```

`switch_task(frame)` (proc.c) returns the address of the frame of the task that should resume.
If it does not switch, it returns the received `frame` as is; if it switches, it returns another task's frame.
Putting that into ESP and then executing RESTORE_ALL + iret restores the other task's registers,
and that task starts running from where it last stopped.

```
 Task A's kernel stack                Task B's kernel stack
 ┌──────────────┐                     ┌──────────────┐
 │ A's pt_regs  │ ◀─ current ESP      │ B's pt_regs  │ ◀─ tsk[B].kern_esp
 └──────────────┘                     └──────────────┘
        │ switch_task:
        │   tsk[A].kern_esp = ESP      (remember where A continues)
        │   B = schedule(cpu)
        │   tss.esp0 = top of B's kernel stack
        │   return tsk[B].kern_esp
        ▼
 movl %eax, %esp → RESTORE_ALL → iret   B starts running
```

- A's frame stays on A's kernel stack. When A is eventually chosen,
  it resumes from `tsk[A].kern_esp` by the same procedure
- The TSS `esp0` is also changed to B's stack. This is so that the next time B is interrupted in Ring 3,
  the CPU switches to B's kernel stack (§8)

### 11.2 When to switch

`switch_task()` actually calls the scheduler only when `switch_request[cpu]` is 1.
Operations that change a task's state (`make_ready()` / `make_wait()`, [kernel.md](kernel.md)) set this flag.
If nothing has changed, each timer interrupt simply returns to the same task.
A request set by the other CPU is noticed at that CPU's next APIC timer interrupt (about every 8.4 ms)
([smp.md §4](smp.md#4-apic-timer)).
Task switches in this kernel are caused by events, not by time slices.

```
 Task 1: wup_tsk(3) → int $0x99 → sys_wup_tsk → make_ready(3)  → switch_request = 1
                                  intr_return → switch_task → schedule: stays on Task 1 (same priority does not preempt)
 Task 1: slp_tsk()  → int $0x99 → sys_slp_tsk → make_wait(1)   → switch_request = 1
                                  intr_return → switch_task → schedule: chooses Task 3
                                  iret → Task 3 starts running right after its slp_tsk
```

### 11.3 Interrupts do not nest

Since all IDT gates are interrupt gates (§3), the CPU sets IF = 0 the moment it enters the kernel,
and IF stays 0 until `iret` returns to Ring 3. Therefore, no other interrupt
interrupts while the kernel is running. There is also no need to count the interrupt nesting depth (`k_nest0/1`) that v0.0.1 had.

Also, interrupts are always received in Ring 3, so the frame always has the complete shape including SS / ESP.
Every frame `switch_task()` handles is the same size.

Two CPUs entering the kernel at the same time cannot be prevented by disabling interrupts. This is prevented by the kernel lock
([smp.md §5](smp.md#5-kernel-lock)). The lock is taken right after SAVE_ALL at the entry, and
released right before RESTORE_ALL in `intr_resume`.

### 11.4 System call return values and waiting

Even a service that enters a wait, like `slp_tsk()`, returns `E_OK` on the spot as a C function.
`c_intr_syscall()` writes it into the frame of the calling task itself (`regs->eax`), then
proceeds to `intr_return`, where it switches to another task.
When the waiting task is chosen later, it receives the `E_OK` that was written in its frame into EAX and
returns from `slp_tsk()`.

`main()` does not enable interrupts (it does not execute `sti`). The `iret` that enters the first task
enables interrupts by loading an EFLAGS with IF = 1.

---

## 12. Keyboard (IRQ 1)

### 12.1 Flow

When a key is pressed, the keyboard controller raises IRQ 1. The entry point has the same shape as the timer's,
proceeding `intr_irq1` (intr.s) → `c_intr_irq1()` (interrupt.c) → `key_intr()` (keyboard.c).

```
 key ──▶ keyboard controller ──IRQ 1──▶ PIC ──vector 0x81──▶ CPU 0
   intr_irq1:  SAVE_ALL → c_intr_irq1()
                            key_intr():  read the scan code with inb(0x60)
                                         convert it to a character
                                         sys_ipsnd_dtq(key_dtq_id, character)
                            send EOI to the PIC
               intr_return → switch_task → RESTORE_ALL → iret
```

The interrupt handler only sends the character to a data queue; it does not display it on the screen.
What displays it is the keyboard task (Task 4), which waits for characters with `rcv_dtq`
([kernel.md §7](kernel.md#7-semaphores-data-queues-and-message-buffers)).
When `sys_ipsnd_dtq()` makes the waiting Task 4 runnable, `switch_request` is set,
and at the exit `intr_return` of the same IRQ 1, it switches to Task 4.

The destination data queue ID `key_dtq_id` is set by Task 4 at startup with the extended service `set_key_dtq(2)`.
While it is still 0 before that, keys are discarded.

### 12.2 Scan codes

The keyboard controller places a "scan code" at port 0x60.
One byte arrives both when a key is pressed and when it is released, and on release bit 7 is 1
(scan code set 1, the BIOS default).

| Scan code | Meaning | What `key_intr()` does |
|---------------|------|-------------------|
| 0x2a / 0x36 (0xaa / 0xb6 on release) | Left/right Shift | Set `shift_down` to 1 / 0 |
| 0x1d (0x9d on release) | Ctrl | Set `ctrl_down` to 1 / 0 |
| 0x01-0x39 | Main keys | Convert to a character with `normal_map[]` / `shift_map[]` |
| Bit 7 is 1 | Key released | Ignore |
| 0x3a and above | Function keys, etc. | Ignore |

Enter becomes `'\r'`, and Backspace becomes `'\b'`.

### 12.3 Ctrl+C

When C (scan code 0x2e) is pressed while holding Ctrl, `key_intr()` prints
"System halted." on the screen and writes command 0xFE to port 0x64 of the keyboard controller.
0xFE is a command that drives the CPU's reset line. `run.sh` starts QEMU with `-no-reboot`,
so QEMU exits without rebooting.

---

## Related documents

- [boot.md](boot.md) — GDT and selector values
- `i386/video.c` — `printk` (used to display exception messages)

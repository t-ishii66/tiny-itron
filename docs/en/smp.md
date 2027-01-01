# SMP: Running on Two CPUs

This document explains how the second CPU is woken up, and how the two CPUs share the kernel's data.
The files covered are `i386/smp.c`, `i386/main.c`, `i386/start.s`, and `i386/intr.s`.

---

## 1. BSP and AP

When the power is turned on, only one of the CPUs runs the BIOS, and the rest wait, stopped.

- **BSP** (Bootstrap Processor): the CPU that runs from the start. In this kernel, CPU 0
- **AP** (Application Processor): a CPU that stays stopped until woken by the BSP. In this kernel, CPU 1

Starting QEMU with `-smp 2` gives one BSP and one AP.

The two CPUs share memory and use the same kernel code and data.
The only things each CPU has separately are the following.

| Per-CPU item | Location |
|---------------|---------|
| Boot-time stack | CPU 0: 0x7A0000, CPU 1: 0x770000 (`start.s`, [boot.md](boot.md)) |
| TSS | `tss[0]`, `tss[1]` (`interrupt.c`, [interrupt.md §8](interrupt.md#8-tss)) |
| Running task | `run_tskid[0]`, `run_tskid[1]` (`sched.c`) |
| Switch request | `switch_request[0]`, `switch_request[1]` |
| Local APIC | One on each CPU (§2) |

---

## 2. Local APIC

The Local APIC is an interrupt controller, one per CPU.
Its registers are memory-mapped at the 4 KB starting from physical address 0xFEE00000.
The address is the same as seen from any CPU, but each CPU sees only its own Local APIC.

The registers this kernel uses are the following (`smp.c`, Intel SDM Vol.3 10.4).

| Offset | Name | Use |
|-----------|------|-------|
| 0x020 | ID | Bits 24-31 are the APIC ID. In QEMU, CPU 0 is 0 and CPU 1 is 1 |
| 0x0B0 | EOI | Writing 0 signals that interrupt processing is complete |
| 0x0F0 | SVR | Setting bit 8 to 1 enables the Local APIC. The low 8 bits are the spurious interrupt vector (0xFF) |
| 0x300 | ICR | Writing it sends a message (IPI) to another CPU (§3) |
| 0x320 | LVT Timer | APIC timer vector and mode |
| 0x380 | Initial Count | APIC timer initial value |
| 0x3E0 | Divide Config | APIC timer divider |

### 2.1 Which CPU am I

`cpu_id()` reads the ID register and returns the value shifted right by 24 bits (0 or 1).
The scheduler uses this as an index into `run_tskid[]` and `switch_request[]`.

### 2.2 External IRQs reach only CPU 0

The PIT (IRQ 0) and the keyboard (IRQ 1) go through the PIC (i8259) as before
([interrupt.md §4](interrupt.md#4-pic-i8259)). The PIC is connected only to CPU 0.
The I/O APIC, which distributes IRQs to multiple CPUs, is not used (because its configuration is complicated).

Therefore, both `sched_tick()`, which counts timed waits, and the keyboard's `key_intr()` run only on CPU 0.

---

## 3. Starting the AP

### 3.1 Procedure

When CPU 0's `main()` calls `smp_start_ap()`, CPU 1 starts running in the following order.

```
 CPU 0 (BSP)                                   CPU 1 (AP)
 smp_start_ap()                                (stopped)
   cpu_num = 1
   ICR ← INIT           ─────────────────────▶ initialized, waits for STARTUP
   (wait)
   ICR ← STARTUP, 3     ─────────────────────▶ in real mode, CS:IP = 0x0300:0000
   (wait)                                        = executes from physical 0x3000 (start.s)
   ICR ← STARTUP, 3     (2nd time; ignored if      start.s: to protected mode
                         it woke on the 1st)       cpu_num == 1 → ap_entry
 run_first_task(0)                               ESP = 0x770000
                                                 ap_main()
```

- The order INIT, STARTUP, STARTUP is the procedure defined by Intel's MultiProcessor Specification
- The ICR destination is "all excluding self" (0x000C0000). Since there are 2 CPUs, this means CPU 1
- An AP that receives the low 8 bits (vector) V of STARTUP starts executing from physical address V × 0x1000.
  V = 3 gives 0x3000, which is where boot.s loaded `start.s` ([boot.md](boot.md))
- The procedure requires waiting 10 ms after INIT and 200 μs after STARTUP. `smp_start_ap()`
  waits with empty loops. The counts are not measured values but values expected to be long enough (QEMU works without waiting)

### 3.2 The branch in start.s

CPU 1 also executes the same `start.s` as CPU 0 from the beginning. The only difference is in one place after entering 32-bit mode.

```
 start32:
   cmpl $0, cpu_num     0 on CPU 0; on CPU 1, CPU 0 has set it to 1
   jne  ap_entry
   (CPU 0)  clear .bss → ESP = 0x7A0000 → main()
 ap_entry:
   (CPU 1)  ESP = 0x770000 → ap_main()      does not clear .bss (CPU 0 is using it)
```

For why `cpu_num` is placed in the loaded image rather than in .bss, see [boot.md](boot.md).

### 3.3 ap_main

```
 ap_main()
   idt_load()           load the IDT built by CPU 0 into this CPU's IDTR too
   tss_init(1)          TSS for CPU 1
   lapic_init()         enable the Local APIC
   apic_timer_init()    start the APIC timer (§4)
   kernel_lock()        (wait until CPU 0 enters its first task)
   create Task 2 and idle Task 6
   run_first_task(1)
```

A task runs on the same CPU as the task that created it (or `main()` / `ap_main()`)
([kernel.md §4.3](kernel.md#43-cpu-affinity-and-idle-tasks)).
So Task 2, which should run on CPU 1, is created by `ap_main()` on CPU 1. Task 4, created by Task 2, also runs on CPU 1.

---

## 4. APIC timer

### 4.1 Why it is needed

A task switch happens only when `switch_request[cpu]` is checked at the kernel exit `intr_return`
([interrupt.md §11](interrupt.md#11-context-switch)).
PIC interrupts do not come to CPU 1, so unless a task on CPU 1 makes a system call, CPU 1 does not enter the kernel.
For example, while the idle task is spinning on CPU 1, even if CPU 0 wakes Task 4 (key input),
CPU 1 cannot notice it.

The APIC timer interrupts each CPU about every 8.4 ms, forcing it to pass through the kernel exit.
The handler `c_intr_apic_timer()` only writes the EOI; the work is done by `switch_task()` at the exit.

```
 CPU 0: IRQ 1 → key_intr → ipsnd_dtq → release_wait(4)   switch_request[1] = 1
 CPU 1: (idle task running) … APIC timer → intr_return → switch_task
        switch_request[1] == 1 → schedule(1) → Task 4
```

### 4.2 Period

The APIC timer counts down from the initial value at a rate of (bus clock ÷ divider), and when it reaches 0 it raises an interrupt and goes back to the initial value (periodic mode).

```
 QEMU bus clock 1 GHz ÷ 16 (Divide Config = 0x03) = 62.5 MHz (1 count = 16 ns)
 initial value 0x80000 (524,288) × 16 ns ≈ 8.4 ms   → about 120 times / second
```

The initial value and divider are the same values as v0.0.1. In a measurement, while the PIT advanced 597 times (about 9.95 seconds),
the APIC timer advanced 1,168 times on each CPU (about 117 times / second).
On real hardware the bus clock is different, so the period also changes.

Both CPUs use the same vector 0x9A.
Unlike the PIT, it does not count timed waits, so the behavior does not change even if the period drifts somewhat.

---

## 5. Kernel lock

### 5.1 One lock protects everything

If the two CPUs modify `tsk[]` or a semaphore at the same time, the data gets corrupted.
This kernel protects all of the kernel's data with a single lock, `kernel_lk`
(a scheme called the Big Kernel Lock).
A CPU takes the lock as soon as it enters the kernel and releases it right before leaving the kernel.
At any time, at most one CPU is executing kernel code.

```
 intr_irq0 / intr_irq1 / intr_apic_timer / intr_syscall
   SAVE_ALL
   call kernel_lock       ← take (if the other CPU holds it, spin and wait)
   call c_intr_...        C handler
 intr_return:
   call switch_task       scheduler
   movl %eax, %esp        to the stack of the task to resume
 intr_resume:
   call kernel_unlock     ← release
   RESTORE_ALL
   iret
```

- Interrupts are disabled inside the kernel ([interrupt.md §11.3](interrupt.md#113-interrupts-do-not-nest)).
  The CPU holding the lock is never interrupted, so the lock is released quickly
- Exception entry points (#GP, etc.) do not take the lock. This is because they only display and stop
- `main()` / `ap_main()` also take the lock before creating tasks. They go from `run_first_task()` through `start_task`
  into `intr_resume`, and release it there

### 5.2 Why it is released right before RESTORE_ALL

Once the lock is released, the other CPU becomes able to modify the frame of task A that was just left
(`release_wait()` writes a return value into the frame's EAX. [kernel.md §6.3](kernel.md#63-rewriting-the-return-value)).
Therefore, the lock must not be released while ESP still points to A's frame.
After moving to the stack of the next task B with `movl %eax, %esp`, no one touches A's frame.

### 5.3 Spinlock with xchgl

```c
static int
xchg(volatile int *lock, int value)
{
	__asm__ volatile ("xchgl %0, %1" : "+r"(value), "+m"(*lock) : : "memory");
	return value;
}

void kernel_lock(void)   { while (xchg(&kernel_lk, 1) != 0) ; }
void kernel_unlock(void) { xchg(&kernel_lk, 0); }
```

`xchgl` is an instruction that swaps the values of a register and memory. When the operand is memory, the CPU locks the bus and
performs the read and the write as a single operation. Even if the two CPUs execute `xchg(&kernel_lk, 1)` at the same time,
only one of them receives the old value 0 (can take the lock).

### 5.4 One lock is enough for screen output too

VGA writes by `printk` and `print_at` are also all done inside the kernel (with the lock held).
Therefore, no separate lock is needed for the screen. v0.0.1 had a separate `video_lk` for the screen.

---

## 6. Checking

You can look at the two CPUs with GDB ([debug.md](debug.md)).

```
(gdb) info threads          Thread 1 = CPU 0, Thread 2 = CPU 1
(gdb) print run_tskid       e.g. {1, 2}  (Task 1 on CPU 0, Task 2 on CPU 1)
(gdb) print tsk[4].cpu      1
```

---

## Related documents

- [boot.md](boot.md) — `start.s`, `cpu_num`, memory map
- [interrupt.md](interrupt.md) — IDT, TSS, context switch
- [kernel.md](kernel.md) — Scheduler, CPU affinity
- [debug.md](debug.md) — Looking at the two CPUs with GDB

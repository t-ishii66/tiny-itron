# smp.c / smp.h / smpP.h

Target files: `i386/smp.c`, `i386/smp.h`, `i386/smpP.h`

## Overview

The SMP (Symmetric Multi-Processing) support module. For a 2-CPU configuration, it provides
Local APIC initialization, spinlocks, APIC timer setup, and the AP (Application Processor)
startup sequence.

The SMP architecture of this kernel has the following characteristics:
- The I/O APIC is not used (PIC only; external IRQs are delivered only to CPU 0)
- The Local APIC is used for CPU identification (APIC ID), the APIC timer, and EOI
- Spinlocks are `xchgl`-based and can also be called from Ring 3

## Constants and Macros

### APIC Register Addresses (smpP.h)

The base address of the Local APIC is fixed at `0xFEE00000`.

| Constant | Value | Description |
|------|------|------|
| `APIC_BASE` | `0xFEE00000` | Local APIC base address |
| `APIC_ID` | `APIC_BASE + 0x020` | APIC ID register |
| `APIC_VERSION` | `APIC_BASE + 0x030` | APIC version register |
| `APIC_EOI` | `APIC_BASE + 0x0B0` | EOI (End of Interrupt) register |
| `APIC_SVR` | `APIC_BASE + 0x0F0` | Spurious interrupt vector register |
| `APIC_ICR_LOW` | `APIC_BASE + 0x300` | ICR (Interrupt Command Register) low |
| `APIC_ICR_HIGH` | `APIC_BASE + 0x310` | ICR high |
| `APIC_LVT_TIMER` | `APIC_BASE + 0x320` | LVT timer register |
| `APIC_TIMER_INIT_COUNT` | `APIC_BASE + 0x380` | Timer initial count |
| `APIC_TIMER_DIV` | `APIC_BASE + 0x3E0` | Timer divide register |

### APIC Control Flags (smpP.h)

| Constant | Value | Description |
|------|------|------|
| `APIC_ENABLED` | `0x100` | APIC enable bit (bit 8 of the SVR) |
| `APIC_TIMER_DIV_16` | `0x03` | Timer divide value = 16 |
| `APIC_TIMER_PERIODIC` | `0x20000` | Periodic mode (bit 17 of the LVT timer) |

### IPI (Inter-Processor Interrupt) Flags (smpP.h)

| Constant | Value | Description |
|------|------|------|
| `ICR_INIT` | `0x00000500` | INIT IPI |
| `ICR_STARTUP` | `0x00000600` | Startup IPI (SIPI) |
| `ICR_LEVEL_ASSERT` | `0x00004000` | Level assert |
| `ICR_LEVEL_DEASSERT` | `0x00000000` | Level deassert |
| `ICR_ALL_EXCLUDING_SELF` | `0x000C0000` | Deliver to all CPUs except self |

### Timer and Interrupt Vectors (smpP.h)

| Constant | Value | Description |
|------|------|------|
| `MAX_TIMER_COUNT` | `0x00080000` | APIC timer initial count value (about 100 Hz on QEMU) |
| `VECT_APIC` | `0x98` | APIC spurious interrupt vector |
| `VECT_SMP_TIMER0` | `0x9a` | CPU 0 APIC timer interrupt vector |
| `VECT_SMP_TIMER1` | `0x9b` | CPU 1 APIC timer interrupt vector |

## Structures and Types

None.

## Global Variables

### cpu_second

```c
volatile int cpu_second = 0;
```

The BSP-AP handshake variable. Used to notify the BSP that the AP's initialization has completed.
- Initial value 0: AP not started
- The AP sets it to 1 at the end of `smp_ap_init()`
- The BSP waits by polling with `while (!cpu_second)` inside `smp_init()`

The `volatile` declaration prevents the polling loop from being removed by compiler optimization.

## Function Reference

### smp_lock

```c
void smp_lock(unsigned long *p)
```

**Summary:** Acquires an `xchgl`-based spinlock.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `p` | `unsigned long*` | Pointer to the lock variable (0=unlocked, 1=locked) |

**Return value:** None (`void`)

**Processing:**

1. Atomically exchange `*p` with 1 using `cxchg(p, 1)` and get the old value
2. If the old value is 0 (unlocked), return from the function (lock acquired successfully)
3. If the old value is 1 (locked by someone else), execute the `pause` instruction and spin-wait
4. Go back to 1 and retry

**Callers:** Protection of critical sections within the kernel

**Notes:**
- `cxchg` is an assembly macro that executes the `xchgl` instruction. Because `xchgl` implicitly has the LOCK prefix, an explicit `lock` is unnecessary.
- The `pause` instruction improves the performance of spin loops and reduces power consumption in hyper-threading environments.
- Because it does not use `cli`/`sti`, it can also be safely called from Ring 3 (user mode).

---

### smp_unlock

```c
void smp_unlock(unsigned long *p)
```

**Summary:** Releases a spinlock.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `p` | `unsigned long*` | Pointer to the lock variable |

**Return value:** None (`void`)

**Processing:**

Atomically sets `*p` to 0 (unlocked) with `cxchg(p, 0)`.

**Callers:** Used as a pair with `smp_lock()`

**Notes:** Because it uses `xchgl`, it also functions as a memory barrier.

---

### smp_eoi

```c
void smp_eoi(void)
```

**Summary:** Sends an EOI (End of Interrupt) to the Local APIC.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Writes 0 to the APIC EOI register (`0xFEE000B0`).

**Callers:** `c_intr_smp_timer0()`, `c_intr_smp_timer1()`

**Notes:** It must always be called after handling an APIC interrupt (APIC timer, etc.). If the EOI is not sent, the next interrupt is not delivered.

---

### cpu_lock

```c
void cpu_lock(void)
```

**Summary:** Disables interrupts (CLI wrapper).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Calls `ccli()` to execute the `cli` instruction.

**Callers:** Inside syscall handlers (Ring 0 context)

**Notes:** Usable only in Ring 0. Calling it from Ring 3 raises a #GP exception.

---

### cpu_unlock

```c
void cpu_unlock(void)
```

**Summary:** Enables interrupts (STI wrapper).

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

Calls `csti()` to execute the `sti` instruction.

**Callers:** Used as a pair with `cpu_lock()`

**Notes:** Usable only in Ring 0.

---

### apic_write

```c
static void apic_write(unsigned long reg, unsigned long val)
```

**Summary:** Writes a value to a Local APIC register.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `reg` | `unsigned long` | Physical address of the register (`APIC_BASE + offset`) |
| `val` | `unsigned long` | Value to write |

**Return value:** None (`void`)

**Processing:**

Casts `reg` to `volatile unsigned long*` and performs an MMIO write.

**Callers:** `smp_init()`, `smp_ap_init()`

**Notes:** `volatile` prevents compiler optimization and ensures the MMIO access is actually performed.

---

### apic_read

```c
static unsigned long apic_read(unsigned long reg)
```

**Summary:** Reads a value from a Local APIC register.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `reg` | `unsigned long` | Physical address of the register |

**Return value:** `unsigned long` -- the value of the register.

**Processing:**

Casts `reg` to `volatile unsigned long*` and performs an MMIO read.

**Callers:** `smp_init()`, `smp_ap_init()`

**Notes:** None.

---

### delay_loop

```c
static void delay_loop(int count)
```

**Summary:** A delay using a simple busy-wait loop.

**Arguments:**

| Argument | Type | Description |
|------|------|------|
| `count` | `int` | Number of loop iterations |

**Return value:** None (`void`)

**Processing:**

Spins idly for the specified number of iterations with a countdown loop using a `volatile int`.

**Caller:** `smp_init()` (waiting after sending the INIT IPI/SIPI)

**Notes:** `volatile` keeps the compiler from removing the loop through optimization. The actual delay time depends on CPU speed.

---

### smp_init

```c
void smp_init(void)
```

**Summary:** SMP initialization for the BSP (CPU 0). Performs APIC setup, sends the SIPI to the AP, and starts tasks.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. **Enable the BSP's Local APIC:**
   - Set the `APIC_ENABLED` bit in the SVR (Spurious Vector Register)
   - Set the spurious vector to `VECT_APIC` (0x98)

2. **Set up the BSP's APIC timer:**
   - Set the divide value to `APIC_TIMER_DIV_16` (divide by 16)
   - Set the `VECT_SMP_TIMER0` (0x9a) vector in periodic mode (`APIC_TIMER_PERIODIC`)
   - Set the initial count to `MAX_TIMER_COUNT` (0x80000)

3. **Register IDT entries:**
   - `VECT_SMP_TIMER0` → `intr_smp_timer0`
   - `VECT_SMP_TIMER1` → `intr_smp_timer1`
   - `VECT_APIC` → `intr_default` (for spurious interrupts)

4. **Send the INIT IPI:**
   - Assert INIT with `ICR_ALL_EXCLUDING_SELF | ICR_INIT | ICR_LEVEL_ASSERT`
   - Wait with `delay_loop(100000)`
   - Deassert INIT with `ICR_LEVEL_DEASSERT`
   - Wait with `delay_loop(100000)`

5. **Send the SIPI (Startup IPI) (twice):**
   - Send a SIPI with vector 0x03 using `ICR_ALL_EXCLUDING_SELF | ICR_STARTUP | 0x03`
   - Vector 0x03 means physical address 0x3000 (where `start.s` is placed)
   - Sent twice, following Intel's recommendation

6. **Wait for the AP handshake:**
   - Poll with `while (!cpu_second)`

7. **Start the timer and keyboard:**
   - Start the PIT timer (IRQ0) with `timer_start()`
   - Enable the keyboard (IRQ1) with `key_start()`

8. **Start the task:**
   - `start_first_task()` transitions to `first_task` in Ring 3 via `ltr(SEL_TSS0)` + ESP load + `ret` → `RESTORE_ALL` + `iret`

**Caller:** `main()` (BSP path)

**Notes:**
- `start_first_task()` does not return. It loads the Task Register with `ltr`, loads `proc[1].kern_esp` into ESP, and transitions to Ring 3 via `ret` → `intr_return_restore` → `RESTORE_ALL` + `iret`.
- The SIPI vector value `0x03` means "the AP's start physical address / 0x1000". In other words, `0x03 * 0x1000 = 0x3000`.
- The timer and keyboard are started after the AP's handshake completes. This prevents interrupts from occurring before the AP's initialization has completed.

---

### smp_ap_init

```c
void smp_ap_init(void)
```

**Summary:** Initialization of the AP (CPU 1). Performs TSS load, APIC setup, and task startup.

**Arguments:** None

**Return value:** None (`void`)

**Processing:**

1. **Enable the Local APIC:**
   - Set the `APIC_ENABLED` bit in the SVR
   - Set the spurious vector to `VECT_APIC` (0x98)

2. **Set up the APIC timer:**
   - Set the divide value to `APIC_TIMER_DIV_16`
   - Set the `VECT_SMP_TIMER1` (0x9b) vector in periodic mode
   - Set the initial count to `MAX_TIMER_COUNT`

3. **Handshake:**
   - Notify the BSP that initialization is complete with `cpu_second = 1`

4. **Start the task:**
   - `start_second_task()` transitions to `second_task` in Ring 3 via `ltr(SEL_TSS1)` + ESP load + `ret` → `RESTORE_ALL` + `iret`

**Caller:** `main()` (AP path)

**Notes:**
- `start_second_task()` does not return.
- The AP uses the APIC timer vector dedicated to CPU 1 (`VECT_SMP_TIMER1` = 0x9b). As a result, a handler different from CPU 0's timer (`VECT_SMP_TIMER0`) is called.
- Because the IDT is in shared memory, the BSP has already registered the `VECT_SMP_TIMER1` entry. There is no need to re-register it on the AP side.

## Supplementary Notes

### Overall Picture of the AP Startup Sequence

```
BSP (CPU 0):                          AP (CPU 1):
  smp_init()
    enable APIC
    set up APIC timer
    register IDT
    send INIT IPI ─────────────────→  reset
    delay
    send SIPI (0x03) ──────────────→  start executing at 0x3000 (start.s)
    delay                               transition to Protected Mode
    send SIPI (2nd) ───────────────→  (ignored if already running)
    wait while (!cpu_second)            run.s → main() → smp_ap_init()
                                          enable APIC
                                          set up timer
    detect cpu_second=1 ←──────────   cpu_second = 1
    timer_start()                         start_second_task()
    key_start()                           ltr + ESP load + ret
    start_first_task()                    → RESTORE_ALL + iret
    ltr + ESP load + ret                  → Ring 3 second_task()
    → RESTORE_ALL + iret
    → Ring 3 first_task()
```

### Choosing Between Spinlocks

| Lock | Instruction | Ring | Usage |
|--------|------|------|------|
| `smp_lock`/`smp_unlock` | `xchgl` | 0, 3 | Mutual exclusion between CPUs (callable from user mode) |
| `cpu_lock`/`cpu_unlock` | `cli`/`sti` | 0 only | Disabling interrupts within a CPU (used inside syscall handlers) |

### APIC Timer Period

`MAX_TIMER_COUNT = 0x80000` (524,288), divide by 16. About 100 Hz (10ms period) in the QEMU environment.
This value has been tuned to give CPU 1 an appropriate time slice in QEMU's TCG mode.

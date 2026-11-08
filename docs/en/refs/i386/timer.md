# timer.md

Target files: `i386/timer.c`, `i386/timer.h`, `i386/timerP.h`

## Overview

The driver for the Intel 8253/8254 PIT (Programmable Interval Timer). It is used as CPU 0's system timer and generates IRQ0 interrupts at about 60Hz (16.67ms period). It counts timer ticks, displays them on the VGA screen, and calls the scheduler's timeout processing.

CPU 1 does not use the PIT and operates with the Local APIC timer only.

## Constants and Macros

### timerP.h

| Constant | Value | Description |
|------|------|------|
| `FREQ` | `1193182L` | Input clock frequency of the PIT (Hz). The IBM PC standard 1.193182 MHz |
| `SQUARE` | `0x36` | PIT control register setting. Counter 0, LSB/MSB order, mode 3 (square wave), binary count |
| `HZ` | `60` | Timer interrupt frequency (Hz) |

### Derived Values

| Formula | Value | Description |
|--------|------|------|
| `FREQ / HZ` | 19886 (0x4DBE) | PIT counter initial value. The effective period is about 16.67ms |

### io.h (I/O Port Addresses)

| Constant | Value | Description |
|------|------|------|
| `IO_TIMER_0` | `0x40` | PIT counter 0 data port |
| `IO_TIMER_1` | `0x41` | PIT counter 1 data port |
| `IO_TIMER_2` | `0x42` | PIT counter 2 data port |
| `IO_TIMER_C` | `0x43` | PIT control register (mode command register) |

## Structures and Types

None.

## Global Variables

| Variable name | Type | Initial value | Description |
|--------|------|--------|------|
| `timer_ticks` | `volatile unsigned long` | `0` | Tick counter incremented by CPU 0's PIT interrupt. Displayed at (3, 21) on the VGA screen |

## Function Reference

### timer_init

```c
void timer_init(void);
```

**Summary:** Initializes PIT counter 0 in square-wave mode and sets up periodic IRQ0 interrupts.

**Arguments:** None

**Return value:** None

**Processing:**

1. Compute the count value: `count = FREQ / HZ` = 1193182 / 60 = 19886
2. Output `SQUARE` (`0x36`) to the control register (`IO_TIMER_C` = 0x43)
   - Select counter 0, 16-bit access in LSB→MSB order, mode 3 (square wave generation)
3. Output the lower 8 bits of the count value to the counter 0 data port (`IO_TIMER_0` = 0x40)
4. Output the upper 8 bits of the count value to the counter 0 data port
5. Display an initialization-complete message with printk

**Caller:** `main()` (`i386/main.c`)

**Notes:**
- At this point IRQ0 is still masked. No interrupt occurs until `timer_start()` is called.
- The PIT operates in mode 3 (square wave). The output waveform is HIGH for the first half of the period and LOW for the second half.

---

### timer_intr

```c
void timer_intr(unsigned char apic, unsigned long delta);
```

**Summary:** A timer processing function called from the timer interrupt handler. Updates the tick counter, displays it on the VGA, and performs the scheduler's timeout processing.

**Arguments:**

| Parameter | Type | Description |
|------------|------|------|
| `apic` | `unsigned char` | Identifier of the CPU that received the interrupt. 0 = CPU 0 (BSP), 1 = CPU 1 (AP) |
| `delta` | `unsigned long` | Timer tick increment (normally 1) |

**Return value:** None

**Processing:**

1. If `apic == 0` (CPU 0):
   - Increment `timer_ticks`
   - If `timer_ticks >= 1000000000UL`, reset it to 0 (wraparound to prevent overflow)
   - Display the tick value at row 3, column 21 of the VGA screen in green (attribute 0x0B) with a width of 10 digits, using `vga_write_dec_at(3, 21, timer_ticks, 10, 0x0B)`
   - Call `sys_isig_tim(0)` to advance the system time by TIC_NUME (~17ms)
2. Common to all CPUs: call `sched_timeout(apic, delta)` to perform the scheduler's timeout processing

**Callers:**
- `c_intr_irq0()` (`i386/interrupt.c`) -- CPU 0's PIT interrupt (apic=0)

**Notes:**
- Only CPU 0's PIT handler (`c_intr_irq0`) calls `timer_intr`. CPU 1's APIC timer (`c_intr_smp_timer1`) only sends the EOI and does not call `timer_intr`. As a result, the delta-encoded timeout queue is decremented accurately only by the PIT's ~17ms period (HZ=60).
- `sched_timeout()` is the scheduler function that handles task sleep timeouts (`tslp_tsk`, `dly_tsk`).

---

### timer_stop

```c
void timer_stop(void);
```

**Summary:** Masks IRQ0 (the PIT timer interrupt) to stop PIT interrupts.

**Arguments:** None

**Return value:** None

**Processing:**

1. Call `irq_mask_on(1)` to mask IRQ0

**Caller:** Currently unused

**Notes:**
- The argument to `irq_mask_on()` is a bitmask, and bit 0 corresponds to IRQ0. The argument `1` means masking IRQ0.

---

### timer_start

```c
void timer_start(void);
```

**Summary:** Unmasks IRQ0 (the PIT timer interrupt) to enable PIT interrupts.

**Arguments:** None

**Return value:** None

**Processing:**

1. Call `irq_mask_off(1)` to unmask IRQ0

**Caller:** `smp_init()` (`i386/smp.c`) -- called after the BSP confirms that the AP has finished starting up

**Notes:**
- Starting the timer is called inside `smp_init()` together with `key_start()`. This is to delay PIT interrupts until the AP's initialization has completed.
- The argument to `irq_mask_off()` is a bitmask, and bit 0 corresponds to IRQ0. The argument `1` means unmasking IRQ0.

## Supplementary Notes

- Only CPU 0 uses the PIT. CPU 1's timer operates with the Local APIC timer only.
- Effective timer period: 1193182 / 60 = 19886.37 counts. Due to integer truncation, the actual frequency is about 60.0006 Hz.
- `timer_ticks` is declared `volatile`, so it can be safely referenced between the interrupt handler and the main code.
- The VGA display position (3, 21) is used as part of the kernel status display area.

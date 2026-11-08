# keyboard.md

Target files: `i386/keyboard.c`, `i386/keyboard.h`, `i386/keyboardP.h`

## Overview

The PS/2 keyboard driver. On the IRQ1 interrupt it reads a scan code, converts it to an ASCII character, and sends it to the keyboard task (`kbd_task`) via a DTQ (data queue). The ISR sends the character to DTQ 2 with `ipsnd_dtq`, and kbd_task receives it with a blocking `rcv_dtq`.

Only the US ASCII keyboard layout is supported. It tracks the modifier state of the SHIFT and CTRL keys.

## Constants and Macros

### keyboardP.h

| Constant | Value | Description |
|------|------|------|
| `SHIFT` | `0x1` | Bit flag indicating the SHIFT key is pressed |
| `CTRL` | `0x2` | Bit flag indicating the CTRL key is pressed |

### keyboard.c

### io.h (I/O Port Addresses)

| Constant | Value | Description |
|------|------|------|
| `IO_KEY` | `0x60` | Keyboard data port (reading scan codes) |
| `IO_KEY_CNT` | `0x61` | Keyboard controller status port |
| `IO_KEY_CS` | `0x64` | Keyboard controller command/status port |

## Structures and Types

None.

## Global Variables

| Variable name | Type | Scope | Initial value | Description |
|--------|------|----------|--------|------|
| `key_dtq_id` | `int` | `extern` | `0` | DTQ ID to which keyboard input is sent. Set by `kbd_task` with `set_key_task(2)`. When 0, no DTQ send is performed |
| `mode` | `int` | `static` | `0` | Current state of the modifier keys (a combination of the `SHIFT`/`CTRL` bits) |
| `scode[76]` | `char[]` | `static` | (table) | Scan code → ASCII conversion table for the normal state |
| `scode_sh[76]` | `char[]` | `static` | (table) | Scan code → ASCII conversion table when SHIFT is pressed |

## Function Reference

### key_init

```c
void key_init(void);
```

**Summary:** Initializes the keyboard driver. Resets the modifier key state and the DTQ ID.

**Arguments:** None

**Return value:** None

**Processing:**

1. Reset `mode` to 0 (clear modifier key state)
2. Reset `key_dtq_id` to 0
3. Display an initialization-complete message with printk

**Caller:** `main()` (`i386/main.c`)

**Notes:**
- At this point IRQ1 is still masked. No keyboard interrupt occurs until `key_start()` is called.

---

### key_start

```c
void key_start(void);
```

**Summary:** Unmasks IRQ1 (the keyboard interrupt) to enable keyboard interrupts.

**Arguments:** None

**Return value:** None

**Processing:**

1. Call `irq_mask_off(2)` to unmask IRQ1

**Caller:** `smp_ap_init()` (`i386/smp.c`) -- called after the initialization of the AP (CPU 1) completes

**Notes:**
- The argument `2` to `irq_mask_off()` is a bitmask (bit 1 = IRQ1).
- It is enabled at the same timing as the timer (`timer_start()`).

---

### key_intr

```c
int key_intr(void);
```

**Summary:** The keyboard interrupt service routine (ISR). Reads a scan code, converts it to an ASCII character, and sends it to the keyboard task via the DTQ.

**Arguments:** None

**Return value:** Always `0`

**Processing:**

1. **Read the scan code:** read the scan code from `IO_KEY` (0x60)
2. **Controller control:** send `0xad` (disable keyboard) → `0xae` (enable keyboard) to `IO_KEY_CS` (0x64) to reset the controller
3. **Key release handling:** if bit 7 of the scan code is set (key release):
   - `0xaa` (left SHIFT release) or `0xb6` (right SHIFT release): clear the `SHIFT` bit from `mode`
   - `0x9d` (CTRL release): clear the `CTRL` bit from `mode`
   - In either case, return 0 and finish
4. **Modifier key press handling:**
   - `0x2a` (left SHIFT) or `0x36` (right SHIFT): set the `SHIFT` bit in `mode`, return 0
   - `0x1d` (CTRL): set the `CTRL` bit in `mode`, return 0
5. **Ctrl+C handling:** if `mode & CTRL` and the scan code is 0x2e ('c'):
   - Disable interrupts with `ccli()`
   - Display "System halted by Ctrl+C" on the VGA with `vga_write_at`
   - Output `0xFE` to `IO_KEY_CS` (0x64) to send a CPU reset pulse
   - If QEMU was started with the `-no-reboot` option, it exits cleanly
   - Halt in an `hlt` loop (fallback)
6. **ASCII conversion:** if `mode & SHIFT`, convert the scan code to an ASCII character with `scode_sh[c]`, otherwise with `scode[c]`
7. **DTQ send:** if `key_dtq_id > 0`, send the character to the data queue with `ipsnd_dtq(0, key_dtq_id, ch)`. If kbd_task is waiting in `rcv_dtq`, it is woken up

**Caller:** `c_intr_irq1()` (`i386/interrupt.c`) -- IRQ1 interrupt handler

**Notes:**
- Because it runs in ISR context, blocking operations are forbidden. `ipsnd_dtq` is the non-blocking DTQ send for ISRs.
- The first argument `0` of `ipsnd_dtq(0, key_dtq_id, ch)` indicates the apic ID (CPU 0). IRQ1 is delivered only to CPU 0 via the PIC, but because `sched_next_tsk` inside `ipsnd_dtq` sets `next_tsk_flag` for both CPUs, the keyboard task (Task 4) on CPU 1 is also woken up at the next APIC timer interrupt.
- If the DTQ is full, `ipsnd_dtq` overwrites the head data and stores it (the `fsnd_dtq` specification).
- No bounds checking is done for scan codes that exceed the index range (0-75) of the scan code tables.

## Supplementary Notes

### Scan Code Table (scode[])

Corresponds to Set 1 scan codes for the US ASCII layout. The main mappings are as follows:

| Scan code | Normal | SHIFT |
|----------------|------|-------|
| 0x02-0x0B | `1234567890` | `!@#$%^&*()` |
| 0x10-0x19 | `qwertyuiop` | `QWERTYUIOP` |
| 0x1E-0x26 | `asdfghjkl` | `ASDFGHJKL` |
| 0x2C-0x35 | `zxcvbnm,./` | `ZXCVBNM<>?` |
| 0x39 | ` ` (Space) | ` ` (Space) |
| 0x0E | `\b` (Backspace) | `\b` (Backspace) |
| 0x0F | `\t` (Tab) | `\t` (Tab) |
| 0x1C | `\r` (Enter) | `\r` (Enter) |

### Ctrl+C Shutdown

Pressing the 'C' key (scan code 0x2e) while holding the Ctrl key stops the kernel.
In ISR context (Ring 0), it sends a CPU reset pulse via the keyboard controller
with `outb(0x64, 0xFE)`. Combined with QEMU's `-no-reboot` option,
this is the mechanism that makes the QEMU process exit cleanly.

### Interrupt Flow

```
IRQ1 occurs (CPU 0)
  -> intr_irq1 (intr.s)
    -> save
    -> c_intr_irq1 (interrupt.c)
      -> key_intr()        -- scan code processing (including Ctrl+C check), DTQ send with ipsnd_dtq
      -> i8259_reenable()  -- send EOI
    -> intr_leave           -- task switch decision
    -> RESTORE_ALL + iret
```

### Cooperation with the Keyboard Task

- For `key_dtq_id`, `kbd_task` (Task 4) sets the DTQ ID with `set_key_task(2)` at startup
- `kbd_task` waits blocking in `rcv_dtq(2)` → a character arrives in the DTQ via the ISR's `ipsnd_dtq` → wakes up → VGA echo
- kbd_task accumulates characters in a local buffer, and on Enter sends the line string to Task 1 via MBF 1 with `psnd_mbf(1, buf, len)`

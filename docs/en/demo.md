# Demo: Reading the Screen

This document explains what the demo that appears on screen when started with `./run.sh` displays, and which kernel features it uses.
The files covered are `kernel/user.c` (the demo tasks), `lib/lib.c`, `include/exd.h`, and `i386/video.c`.

---

## 1. Screen

```
  TinyITRON/386 SMP (2 CPU)                             [Ctrl+C to quit]
  ============================================================================

    Timer     tick =        398                     ← ① number of PIT interrupts

  [CPU0] Task1 |  #      16    mbf: hi              ← ② line received
                                                   
  [CPU0] Task3 |  #      16   [LOCK]---+            ← ③ holds the semaphore
                                        \
                                         +---> Shared (sem 1)    #       21
                                        
  [CPU1] Task2 -  #      66   [BUSY]---+            ← ③ could not take it
                                        
  [CPU1] Task4 \  > _                               ← ④ key input

                      .---------.             .---------.
                      |  CPU 0  |             |  CPU 1  |
                      | Task1,3 |---[ BKL ]---| Task2,4 |
                      |  Idle5  |             |  Idle6  |
                      '---------'             '---------'
                            \                     /
                             '--- Shared Memory ---'

  Copyright (c) 2000-2026 t-ishii66. All rights reserved.
```

Each task's line is laid out in the order "CPU it runs on", "task name", "spinning symbol", "loop count".
The spinning symbol (`| / - \`) advances each time the loop goes around once, so you can tell at a glance that the task is running.

| No. | Display | What it represents |
|-----:|------|--------------|
| ① | `Timer tick =` | The number of PIT interrupts, `timer_ticks`. Increases by 60 per second. Written directly by the PIT interrupt handler (`c_intr_irq0()`) |
| ② | After `mbf:` | The line typed in Task 4. It arrived at Task 1 through message buffer 1. For an empty line, it goes back to `-` |
| ③ | `[LOCK]---+` / `[BUSY]---+` | The contention between Task 2 and Task 3 for semaphore 1 (§3.2) |
| ④ | After `>` | The line being typed from the keyboard. The cursor is also here |

Pressing Ctrl+C exits QEMU ([interrupt.md §12.3](interrupt.md#123-ctrlc)).

---

## 2. Tasks

| ID | Function | CPU | Priority | Created by | Role |
|---:|------|----:|------:|-------------|------|
| 1 | `first_task` | 0 | 15 | `main()` | Creates semaphore 1, message buffer 1, and Task 3. Draws the screen. Takes turns with Task 3 |
| 3 | `usr_main` | 0 | 15 | Task 1 | Takes turns with Task 1. Contends with Task 2 for semaphore 1 |
| 5 | `idle_task` | 0 | 16 | `main()` | Idle task for CPU 0 |
| 2 | `second_task` | 1 | 15 | `ap_main()` | Creates data queue 2 and Task 4. Contends with Task 3 for semaphore 1 |
| 4 | `kbd_task` | 1 | 1 | Task 2 | Displays key input and sends it to Task 1 one line at a time |
| 6 | `idle_task` | 1 | 16 | `ap_main()` | Idle task for CPU 1 |

- A task runs on the same CPU as the side that created it ([kernel.md §4.3](kernel.md#43-cpu-affinity-and-idle-tasks))
- Priority 1 is the highest. Task 4 is made the highest, so when a key arrives, Task 4 runs immediately on CPU 1
- An idle task runs only when all the other tasks on that CPU are waiting

---

## 3. Kernel features used

### 3.1 Task 1 and Task 3: slp_tsk / wup_tsk

The two tasks, on the same CPU 0, repeatedly wake the other and then go to sleep themselves.
They never run at the same time, and always count once each, in turn ([kernel.md §5.1](kernel.md#51-slp_tsk-and-wup_tsk)).

```
 Task 1: count → trcv_mbf (waits up to 20 ticks) → wup_tsk(3) → slp_tsk()
 Task 3:                                              count → dly_tsk(6) → wup_tsk(1) → slp_tsk()
```

`trcv_mbf(1, line, 20)`, in which Task 1 waits for a line, times out (`E_TMOUT`) after 20 ticks (1/3 second).
This timeout determines the speed of the loops of Task 1 and Task 3.

### 3.2 Task 2 and Task 3: semaphore

Task 2 (CPU 1) and Task 3 (CPU 0) increment the shared variable `shared_count` while protecting it with semaphore 1.
This is mutual exclusion between tasks running separately on two CPUs.

```
 One step of each task (semaphore_step):
   rest      do nothing for SEM_REST (40) steps
   take      try pol_sem(1). success → [LOCK]---+, failure → [BUSY]---+ (try again next step)
   hold      for SEM_HOLD (20) steps, shared_count++ each step
   return    sig_sem(1), erase the arrow
```

- While holding the semaphore, an arrow extends from that task's line to `Shared` (`\` for Task 3, `/` for Task 2)
- `pol_sem` returns the result immediately without waiting. Even if it cannot take it, the task keeps counting and displays `[BUSY]`
- Task 2 rests with `dly_tsk(6)` each step, so it counts much faster than Task 3

### 3.3 Flow of key input

```
 key ─IRQ 1─▶ key_intr ─ipsnd_dtq─▶ [dtq 2] ─rcv_dtq─▶ Task 4 ─psnd_mbf─▶ [mbf 1] ─trcv_mbf─▶ Task 1
        interrupt handler on CPU 0           CPU 1                              CPU 0
```

- The keyboard interrupt handler on CPU 0 sends characters one at a time to data queue 2 ([interrupt.md §12](interrupt.md#12-keyboard-irq-1))
- Task 4 on CPU 1 waits with `rcv_dtq`, and when a character arrives it wakes up and displays it.
  CPU 1 switches to Task 4 at the next APIC timer interrupt (within about 8.4 ms) ([smp.md §4](smp.md#4-apic-timer))
- When Enter is pressed (or the line reaches 56 characters), Task 4 sends the line to message buffer 1.
  Task 1 receives it with `trcv_mbf` and displays it after `mbf:`

For how each object works, see [kernel.md §7](kernel.md#7-semaphores-data-queues-and-message-buffers).

---

## 4. Output to the screen

### 4.1 VGA text screen

The screen is 80 × 25 16-bit cells laid out starting from physical address 0xB8000.

```
 address of cell (row, col) = 0xB8000 + (row × 80 + col) × 2

  15      12 11       8 7                 0
 ┌──────────┬──────────┬───────────────────┐
 │ bg color │ fg color │ char code (ASCII) │
 └──────────┴──────────┴───────────────────┘
```

| Value | Color | Use in the demo |
|----|----|--------------|
| 0x07 | Gray | `#`, `>`, separator line |
| 0x08 | Dark gray | Arrows and `Shared` when not in use, copyright notice |
| 0x0A | Light green | Task 1, Task 3 |
| 0x0B | Light cyan | `[CPU0]`, timer |
| 0x0C | Light red | `[BUSY]` |
| 0x0D | Light magenta | `[CPU1]`, Task 2 |
| 0x0E | Yellow | `[LOCK]`, Task 4, received line |
| 0x0F | White | Title |

Writing to a cell shows up on the screen immediately. The BIOS has already set this mode, so no initialization is needed.

### 4.2 Extended services

Tasks run in Ring 3, and 0xB8000 is a kernel page, so tasks cannot write to the screen directly
([boot.md §6](boot.md#6-paging)). So output to the screen is done with custom system calls not in the ITRON specification
(extended services, `include/exd.h`).

| Function | Function code | Behavior (i386/video.c) |
|------|-----------|-------------------|
| `print_at(row, col, s, attr)` | -0xE3 | Write a string |
| `print_dec_at(row, col, n, width, attr)` | -0xE4 | Write a decimal number, right-aligned |
| `clear_screen()` | -0xE5 | Clear the screen |
| `fill_at(row, col, count, c, attr)` | -0xE6 | Write the same character count times |
| `set_key_dtq(dtqid)` | -0xE8 | Decide the data queue keys are sent to |
| `set_cursor(row, col)` | -0xEA | Move the cursor |

The function code values are the same as v0.0.1.

The cursor (the blinking underline) is drawn by the VGA card; it is not a cell.
`video_set_cursor()` writes the high and low bytes of the position (row × 80 + col) to registers 0x0E / 0x0F
of the VGA's CRT controller. It writes the register number to I/O port 0x3D4 and the value to 0x3D5.
The cursor's color is the foreground color of the cell at that position. That is why Task 4's input field is filled with yellow spaces.

---

## 5. Where the numbers come from

| Value | Where | Reason |
|----|------|------|
| 20 ticks (`MBF_WAIT`) | Task 1 | Same as v0.0.1. Counts every 1/3 second |
| 6 ticks (`STEP_PAUSE`) | Task 2, Task 3 | Matched to the time v0.0.1's empty loop took on QEMU. The screen speed becomes almost the same |
| 40 / 20 steps (`SEM_REST` / `SEM_HOLD`) | Semaphore | Same as v0.0.1 |
| 56 characters (`LINE_MAX`) | Task 4 | The input field is columns 20-75 |
| 16 (`dtqcnt`) | Data queue 2 | The number of keys that pile up before Task 4 catches up. Enough for normal typing |
| 256 bytes (`mbfsz`) | Message buffer 1 | Holds 4 typed lines (up to 56 bytes + 4 bytes of length) |

---

## Related documents

- [kernel.md](kernel.md) — Tasks, scheduler, semaphores, data queues, and message buffers
- [smp.md](smp.md) — The two CPUs and the APIC timer
- [interrupt.md](interrupt.md) — Keyboard interrupt, system calls
- [debug.md](debug.md) — Looking at task states with GDB

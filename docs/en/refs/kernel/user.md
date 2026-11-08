# user.c

Target file: `kernel/user.c`

## Overview

Implementation of the user tasks and the educational demo application. It displays on the VGA screen how multiple tasks run as multitasking in the SMP (2 CPU) environment, and makes debugging observation with GDB easy.

On CPU 0, Task 1 and Task 3 run alternately with `wup_tsk`/`slp_tsk`; on CPU 1, Task 2 runs continuously, and Task 4 (keyboard) preempts it at the highest priority. Task 2 and Task 3 perform exclusive access to `shared_count` with a binary semaphore (sem 1), realizing a demo of cross-CPU contention.

All VGA access from user tasks goes through non-ITRON syscalls (`print_at`, `print_dec_at`, `clear_screen`, `fill_at`). No direct `vga_write_at()` calls are made. The header include uses `#include "../include/exd.h"`, and `#include "../i386/video.h"` is not needed.

### Task Configuration

| Task ID | Function | CPU | Priority | Role |
|-----------|------|-----|--------|------|
| 1 | first_task | 0 | 15 (TMAX_TPRI - 1) | Creates the semaphore, MBF, and Task3; counts up |
| 2 | second_task | 1 | 15 (TMAX_TPRI - 1) | Creates Task4; counts up + semaphore |
| 3 | usr_main | 0 | 15 (TMAX_TPRI - 1) | Counts up + semaphore |
| 4 | kbd_task | 1 | 1 (highest) | Keyboard input echo |
| 5 | idle_task | 0 | 16 (TMAX_TPRI) | Idle task (pause loop) |
| 6 | idle_task | 1 | 16 (TMAX_TPRI) | Idle task (pause loop) |

## Constants and Macros

### VGA Color Attributes

| Constant | Value | Color |
|------|-----|-----|
| ATTR_WHITE | 0x0F | White (high intensity) |
| ATTR_GREEN | 0x0A | Green |
| ATTR_CYAN | 0x0B | Cyan |
| ATTR_YELLOW | 0x0E | Yellow |
| ATTR_GREY | 0x07 | Grey (normal intensity) |
| ATTR_DARK | 0x08 | Dark grey |
| ATTR_MAGENTA | 0x0D | Magenta |
| ATTR_RED | 0x0C | Red |

### Screen Layout Row Numbers

| Constant | Value | Content displayed |
|------|-----|---------|
| ROW_HEADER | 0 | Header row ("TinyITRON/386 SMP (2 CPU)") |
| ROW_SEP | 1 | Separator line |
| ROW_TIMER | 3 | Timer tick display (updated by the ISR) |
| ROW_TASK1 | 5 | [CPU0] Task1 count + MBF received string |
| ROW_TASK3 | 7 | [CPU0] Task3 count + LOCK/BUSY/---- |
| ROW_ARROW_UP | 8 | Diagonal line between Task3→Shared (`\`) |
| ROW_SHARED | 9 | Shared counter (protected by sem 1) |
| ROW_ARROW_DN | 10 | Diagonal line between Task2→Shared (`/`) |
| ROW_TASK2 | 11 | [CPU1] Task2 count + LOCK/BUSY/---- |
| ROW_KBD | 13 | [CPU1] Task4 keyboard input echo |
| ROW_COPYRIGHT | 24 | Copyright notice |

### Timing Constants

| Constant | Value | Description |
|------|-----|------|
| DELAY_COUNT | 20000000UL | Number of busy-wait loop iterations |
| COUNTER_WRAP | 10000000UL | Wraparound limit of task_count (returns to 0 at 10M) |
| SEM_HOLD | 20 | Number of shared_count increments while holding the semaphore |
| SEM_REST | 40 | Number of skips after releasing the semaphore before the next acquisition attempt |

### Spinner Character Array

```c
char spin_chars[] = { '|', '/', '-', '\\' };
```

A spinner animation (`|`, `/`, `-`, `\`) is displayed next to each task's counter display. The index is determined by `task_count[id] & 3`, visually indicating that the task is running.

## Structures and Types

There are no structure definitions specific to this file.

## Global Variables

| Variable | Type | Description |
|--------|-----|------|
| `shared_count` | `unsigned long` | Shared counter protected by the semaphore (sem 1). Task 2 and Task 3 access it competitively. Can be checked in GDB with `p shared_count`. Placed in the `.user_data` section (`__attribute__((section(".user_data")))`) |
| `task_count[MAX_TSKID]` | `unsigned long[16]` | Execution count per task. The index is the task ID (1–4 are valid). Can be checked in GDB with `p task_count[1]` etc. Placed in the `.user_data` section (`__attribute__((section(".user_data")))`) |

## Function Reference

### delay

```c
static void delay(void);
```

**Summary:** Delay by busy-waiting. Executes a loop of DELAY_COUNT (20000000) iterations.

**Arguments:** None

**Return value:** None (void)

**Processing:**
Runs an empty loop on the volatile-qualified variable k from 0 to DELAY_COUNT. volatile prevents it from being removed by optimization.

**Called from:** `first_task()`, `usr_main()`, `second_task()`

**Caveats:** The actual delay time depends on the CPU clock and QEMU's emulation speed. `dly_tsk` is implemented, but the busy-wait is used intentionally because it keeps occupying the CPU while the task's execution count is counting up.

---

### draw_header

```c
static void draw_header(void);
```

**Summary:** Draws the initial layout of the VGA screen.

**Arguments:** None

**Return value:** None (void)

**Processing:**
1. Clear the screen with `clear_screen()` (syscall)
2. ROW_HEADER: display "TinyITRON/386 SMP (2 CPU)" and "[Ctrl+C to quit]" with `print_at()`
3. ROW_SEP: display the separator line (=)
4. ROW_TIMER: display the "Timer" "tick =" labels
5. ROW_TASK1: display "[CPU0] Task1 # mbf: -"
6. ROW_TASK3: display "[CPU0] Task3 # ----"
7. ROW_SHARED: display "Shared (sem 1) #"
8. ROW_TASK2: display "[CPU1] Task2 # ----"
9. ROW_KBD: display "[CPU1] Task4 >"
10. ROW_COPYRIGHT: display the copyright notice

**Called from:** `first_task()`

**Caveats:** All VGA display goes through the `clear_screen()` and `print_at()` syscalls. No direct VGA memory access is performed.

---

### first_task

```c
void first_task(void);
```

**Summary:** Task 1 (ID=1, CPU 0, priority TMAX_TPRI-1). Creates the semaphore, the message buffer, and Task 3, and in the main loop runs alternately with Task 3 while counting up.

**Arguments:** None (registered directly in proc_init())

**Return value:** None (void, infinite loop)

**Processing:**

Initialization phase:
1. Create the binary semaphore (sem 1): `cre_sem(1, &csem)` (TA_TFIFO, isemcnt=1, maxsem=1)
2. Create the message buffer (MBF 1): `cre_mbf(1, &cmbf)` (TA_TFIFO, maxmsz=64, mbfsz=256, mbf=NULL for kernel allocation)
3. Create Task 3 (usr_main): `cre_tsk(3, &ctsk)` + `act_tsk(3)` (stack allocated with `tsk_stack_alloc(1024)`, priority TMAX_TPRI-1)
4. Draw the initial screen with `draw_header()`

Main loop:
1. Increment the counter with `task_count[1]++`
2. Display the counter value on VGA with `print_dec_at()`
3. Receive from MBF 1 with a timeout using `trcv_mbf(1, mbf_buf, 20)`, receiving the line string sent from kbd_task. Display the received string on the screen with `print_at()` (truncated to 44 characters). The timeout (20 ticks) serves as pacing
4. Wake up Task 3 with `wup_tsk(3)`
5. Put the invoking task to sleep with `slp_tsk()` (yielding execution to Task 3)

**Called from:** Registered in `proc_init()` (i386/proc.c) as the first task on CPU 0

**Caveats:**
- Task 1 and Task 3 follow a ping-pong pattern, running alternately with wup_tsk/slp_tsk
- MBF 1 uses blocking reception with a timeout (trcv_mbf). If there is no message, it returns with E_TMOUT after 20 ticks
- Because the return value of `trcv_mbf` is `ER_UINT` (unsigned), an `(int)` cast is needed to compare it with E_TMOUT (-50)

---

### usr_main

```c
void usr_main(VP_INT arg);
```

**Summary:** Task 3 (ID=3, CPU 0, priority TMAX_TPRI-1). Uses the binary semaphore (sem 1) competitively with Task 2 (CPU 1) to protect shared_count.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `arg` | `VP_INT` | Task extended information (unused) |

**Return value:** None (void, infinite loop)

**Processing:**

Initialization:
1. Wait for the first wakeup from Task 1 with `slp_tsk()`

Main loop (a 3-phase state machine):
1. **LOCK phase** (`have_sem == 1`):
   - Holding the semaphore. Execute `shared_count++` and display it in green with `print_dec_at()`
   - After incrementing SEM_HOLD (20) times, release the semaphore with `sig_sem(1)`
   - Change the display to "----" with `print_at()`
2. **REST phase** (`have_sem == 0`, `phase_cnt < SEM_REST`):
   - A rest period in which the semaphore is not touched. Increment phase_cnt
3. **ACQUIRE phase** (`phase_cnt >= SEM_REST`):
   - Attempt a non-blocking acquisition with `pol_sem(1)`
   - Success: display "LOCK" (yellow) with `print_at()`, increment shared_count
   - Failure: display "BUSY" (red) with `print_at()` (another CPU holds the lock)

After each phase:
- Busy-wait with `delay()`
- Wake up Task 1 with `wup_tsk(1)`
- Put the invoking task to sleep with `slp_tsk()`

**Called from:** The task dispatcher (execution starts at the function pointer passed to `cre_tsk`)

**Caveats:**
- Reason for using `pol_sem` (non-blocking): using wai_sem (blocking) could lead to a situation where the only running task on CPU 0 is blocked, so it is avoided
- Whether the color of shared_count is green (Task 3) or magenta (Task 2) shows visually which one incremented it last

---

---

### second_task

```c
void second_task(void);
```

**Summary:** Task 2 (ID=2, CPU 1, priority TMAX_TPRI-1). Creates Task 4 (keyboard) and, in the main loop, uses the semaphore competitively while counting up.

**Arguments:** None (registered directly in proc_init())

**Return value:** None (void, infinite loop)

**Processing:**

Initialization phase:
1. Create Task 4 (kbd_task): `cre_tsk(4, &ctsk)` + `act_tsk(4)` (stack allocated with `tsk_stack_alloc(1024)`, priority 1 = highest)

Main loop (a 3-phase state machine, same structure as usr_main):
1. **LOCK phase**: while holding the semaphore, display shared_count in magenta with `print_dec_at()`
2. **REST phase**: rest period (skip SEM_REST times)
3. **ACQUIRE phase**: attempt a non-blocking acquisition with `pol_sem(1)`. Display LOCK/BUSY with `print_at()`

After each phase:
- Busy-wait with `delay()`
- Unlike Task 1, it does not use slp_tsk (runs continuously)

**Called from:** Registered in `proc_init()` (i386/proc.c) as the first task on CPU 1

**Caveats:**
- Because Task 2 does not call slp_tsk and is controlled only by delay(), it uses CPU 1 continuously
- Task 4 (priority 1) preempts it on keyboard input

---

### idle_task

```c
void idle_task(void);
```

**Summary:** Idle task (Task 5/6). Always remains in the RDY state at the lowest priority (TMAX_TPRI) on each CPU.

**Arguments:** None

**Return value:** None (void, infinite loop)

**Processing:** Executes the `pause` instruction in an infinite loop. pause is a hint instruction that reduces CPU power consumption during spin-waits.

**Called from:** Registered in `proc_init()` (i386/proc.c) as Task 5 (CPU 0) and Task 6 (CPU 1)

**Caveats:**
- A safety valve that prevents sched_do_next_tsk from failing to find an RDY task when all user tasks are in the WAI/SLP state
- Without idle_task, a problem occurs in which the CPU "ghost-executes" (keeps running in the context of a task in the WAI state)

---

### kbd_task

```c
void kbd_task(VP_INT arg);
```

**Summary:** Task 4 (ID=4, CPU 1, priority 1 = highest). Echoes keyboard input and sends it line by line to Task 1 via the message buffer (MBF 1).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `arg` | `VP_INT` | Task extended information (unused) |

**Return value:** None (void, infinite loop)

**Processing:**

Initialization:
1. Set the keyboard DTQ ID with `set_key_task(2)` (syscall) (so that the keyboard ISR knows which DTQ to send characters to with `ipsnd_dtq`)

Main loop:
1. Blocking receive on DTQ 2 with `rcv_dtq(2, &data)` (TTS_WAI until a key arrives)
2. For a printable character (0x20–0x7e):
   - Echo it in yellow on the ROW_KBD row with `print_at()` (syscall)
   - Buffer it into `line_buf[line_pos++]`
   - Advance `kbd_col`. When it reaches the right edge (column 76), send to MBF 1 with `psnd_mbf(1, line_buf, line_pos)` and resume from column 20. Clear the row with `fill_at()` (syscall)
3. For Enter (`'\r'`):
   - If `line_pos > 0`, send the line to MBF 1 with `psnd_mbf(1, line_buf, line_pos)`
   - Clear the row with `fill_at()`, reset the cursor and buffer
4. For Backspace (`'\b'`):
   - If `kbd_col > 20 && line_pos > 0`, move the cursor and buffer back by one and clear one character with `fill_at()`

**Called from:** The task dispatcher (execution starts at the function pointer passed to `cre_tsk`)

**Caveats:**
- IRQ1 is delivered to CPU 0 by PIC routing, but because `ipsnd_dtq` in the ISR sets `next_tsk_flag` for both CPUs, Task 4 wakes up on CPU 1's next APIC timer interrupt
- Row clearing uses the `fill_at()` syscall. No direct VGA memory (0xB8000) access is performed
- Sending to MBF 1 uses psnd_mbf (non-blocking). If the buffer is full, the send fails silently
- Up to 63 characters are accumulated in `line_buf[64]` (excluding the NUL terminator)

---

### check_seg

```c
void check_seg(void);
```

**Summary:** Debug display of the segment registers and ESP/EFLAGS.

**Arguments:** None

**Return value:** None (void)

**Processing:**
1. Get the register values with `get_cs()`, `get_ds()`, `get_ss()`, `get_esp()`, `get_eflags()`
2. Output them in hexadecimal format with `printf()`

**Section attribute:** `__attribute__((section(".user_text")))`

**Called from:** Can be called from anywhere for debugging purposes

**Caveats:**
- When running in Ring 3, the expected values are CS=0x5B, DS=0x63, SS=0x6B
- When running in Ring 0, the expected values are CS=0x20, DS=0x28, SS=0x30
- It is placed in the `.user_text` section and uses `printf()` (via syscall), so it can be safely called from Ring 3

## Notes

### Screen Display Colors and Their Meaning

| Color | Attribute value | Where used | Meaning |
|----|--------|---------|------|
| Green (GREEN) | 0x0A | Task 1/3 counters, shared_count (Task 3) | Task activity on CPU 0 |
| Magenta (MAGENTA) | 0x0D | Task 2 counter, shared_count (Task 2) | Task activity on CPU 1 |
| Yellow (YELLOW) | 0x0E | LOCK display, keyboard input | Semaphore acquired successfully, user input |
| Red (RED) | 0x0C | BUSY display | Semaphore acquisition failed (another CPU holds the lock) |
| Cyan (CYAN) | 0x0B | [CPU0]/[CPU1] labels, Timer | CPU identification |
| Dark grey (DARK) | 0x08 | ---- display, initial values | Inactive state |

### Semaphore Contention Demo Flow

```
Task 3 (CPU 0)              Task 2 (CPU 1)
    |                            |
    +-- pol_sem(1) succeeds --+  |
    |   shows "LOCK"           |  +-- pol_sem(1) fails
    |   shared_count++ (green) |  |   shows "BUSY"
    |   (repeat SEM_HOLD times)|  |
    +-- sig_sem(1) release ---+  |
    |   shows "----"           |  +-- pol_sem(1) succeeds
    |   (rest SEM_REST times)  |  |   shows "LOCK"
    |                            |   shared_count++ (magenta)
```

### Variables Observable in GDB

| Variable | Type | Description |
|------|-----|------|
| `shared_count` | unsigned long | Semaphore-protected shared counter |
| `task_count[1]` | unsigned long | Execution count of Task 1 |
| `task_count[2]` | unsigned long | Execution count of Task 2 |
| `task_count[3]` | unsigned long | Execution count of Task 3 |
| `task_count[4]` | unsigned long | Execution count of Task 4 |
| `tsk[5].tskstat` | STAT | State of Task 5 (idle, CPU 0) |
| `tsk[6].tskstat` | STAT | State of Task 6 (idle, CPU 1) |

### Keyboard Input Flow

```
Key press
  ↓
IRQ1 → PIC → delivered to CPU 0
  ↓
key_intr (ISR): ASCII conversion → sent to DTQ 2 with ipsnd_dtq(0, 2, ch)
  ↓
Task 4 waiting in rcv_dtq on DTQ 2 wakes up: next_tsk_flag[0]=next_tsk_flag[1]=1
  ↓
CPU 1's APIC timer interrupt → sched_next_tsk_check
  ↓
sched_do_next_tsk: Task 4 (pri=1) preempts Task 2 (pri=15)
  ↓
kbd_task: rcv_dtq(2) returns the character → accumulated in line_buf + echoed with print_at
  ↓
Enter or end of row: line sent to Task 1 with psnd_mbf(1, line_buf, line_pos)
  ↓
blocks again in rcv_dtq(2) → returns to Task 2
```

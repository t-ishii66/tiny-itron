# sched.c / sched.h

Target files: `kernel/sched.c`, `kernel/sched.h`

## Overview

The scheduler module of the ITRON kernel. It provides priority-based ready queue management, task state transitions, task selection based on CPU affinity, and delta-chain timeout management. It supports an SMP (2 CPU) environment and performs mutual exclusion with the Big Kernel Lock (`kernel_lk`).

The scheduler is not preemptive; it switches tasks **only when triggered by a system call**. It does not perform preemption via timer interrupts, but by issuing a reschedule request to both CPUs with `sched_next_tsk()`, a task switch occurs at the next interrupt.

## Constants and Macros

| Constant | Defined in | Value | Description |
|------|--------|----|------|
| CPU_LOCK | sched.h | 1 | CPU locked state (equivalent to ccli) |
| CPU_UNLOCK | sched.h | 2 | CPU unlocked state (equivalent to csti) |
| DISPATCH_ENABLE | sched.h | 1 | Dispatch enabled |
| DISPATCH_DISABLE | sched.h | 2 | Dispatch disabled |
| DISPATCH_SUSPEND | sched.h | 3 | Dispatch pending |
| TMIN_TPRI | include/config.h | 1 | Minimum priority value (highest priority) |
| TMAX_TPRI | include/config.h | 16 | Maximum priority value (lowest priority) |

## Structures and Types

There are no structure definitions specific to this file. The following types are used:

- `T_LINK` (kernel/types.h) -- doubly linked list node (prev, next)
- `T_TIMEOUT` (kernel/types.h) -- timeout chain element (prev, next, delta)
- `T_TSK` (kernel/types.h) -- task control block (uses the plink and tlink fields)

## Global Variables

| Variable | Type | Scope | Description |
|--------|-----|---------|------|
| `kernel_lk` | `unsigned long` | extern | Big Kernel Lock. Protects all kernel data structures (tsk[], tsk_pri[], sem[], timeout, etc.). sched_do_next_tsk acquires/releases it itself. For everything else, the caller (c_intr_syscall, etc.) has already acquired it |
| `cpu_stat` | `INT` | extern | CPU lock state (CPU_LOCK or CPU_UNLOCK) |
| `dispatch_stat` | `INT` | extern | Dispatch state (DISPATCH_ENABLE, DISPATCH_DISABLE, DISPATCH_SUSPEND) |
| `next_tsk_flag[2]` | `INT[2]` | extern | Reschedule request flag for each CPU. [0]=CPU 0, [1]=CPU 1 |

## Function Reference

### sched_init

```c
void sched_init(void);
```

**Overview:** Initializes the scheduler. Initializes the priority queues and the timeout chain as empty doubly linked lists.

**Arguments:** None

**Return value:** None (void)

**Processing:**
1. For priorities TMIN_TPRI (1) through TMAX_TPRI (16), initialize `tsk_pri[i]` to a self-referencing empty list (next = prev = &tsk_pri[i])
2. Set `cpu_stat` to CPU_UNLOCK
3. Set `dispatch_stat` to DISPATCH_ENABLE
4. Initialize `timeout` to a self-referencing empty list
5. Clear `next_tsk_flag[0]` and `next_tsk_flag[1]` to 0

**Called from:** `itron_init()` (kernel/kernel.c)

**Notes:** None

---

### sched_ins

```c
ER sched_ins(PRI pri, T_LINK* link);
```

**Overview:** Inserts a task's link node at the tail of the ready queue for the specified priority.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `pri` | `PRI` | Priority (1-16) |
| `link` | `T_LINK*` | Pointer to the plink field of the task to insert |

**Return value:**
- `E_OK` -- success
- `E_PAR` -- priority out of range (pri < TMIN_TPRI or pri > TMAX_TPRI)

**Processing:**
1. Range check on the priority
2. Insert `link` at the tail (prev side) of the `tsk_pri[pri]` list

**Precondition:** caller holds `kernel_lk`

**Called from:** `sched_hold_tsk()`, `sys_act_tsk()`, `sys_wup_tsk()`, `sched_timeout()`, task-resume processing of each synchronization object

**Notes:** FIFO order -- tasks with the same priority are appended to the tail of the queue, so a task inserted earlier is selected earlier.

---

### sched_rem

```c
void sched_rem(T_LINK* link);
```

**Overview:** Removes a task's link node from the ready queue.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `link` | `T_LINK*` | Pointer to the plink field of the task to remove |

**Return value:** None (void)

**Processing:**
1. Remove `link` from the doubly linked list (connect the preceding and following nodes to each other)

**Precondition:** caller holds `kernel_lk`

**Called from:** `sched_hold_tsk()`, task state changes in general

**Notes:** Calling it when link is not inserted in a list results in undefined behavior.

---

### sched_hold_tsk

```c
ID sched_hold_tsk(ID tskid, STAT s);
```

**Overview:** Changes a task's state and readjusts its position in the ready queue.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `tskid` | `ID` | Task ID |
| `s` | `STAT` | New task state (TTS_RDY, TTS_WAI, TTS_SUS, etc.) |

**Return value:** `E_OK` -- always succeeds

**Processing:**
1. Remove the task's plink from the ready queue with `sched_rem()`
2. Update `tsk[tskid].tskstat` to the new state s
3. Reinsert into the ready queue with `sched_ins()` based on the task's current priority (`tskpri`)

**Precondition:** caller holds `kernel_lk`

**Called from:** Processing that moves a task into a waiting state, such as `sys_slp_tsk()`, `sys_wai_sem()`, `sys_wai_flg()`

**Notes:** A task stays in the ready queue even when its state is TTS_WAI or similar. Because sched_do_next_tsk selects only TTS_RDY tasks, tasks in the WAI state are skipped.

---

### sched_next_tsk

```c
ID sched_next_tsk(W apic);
```

**Overview:** Sends a reschedule request to both CPUs. Called from interrupt handlers, it sets flags so that a task switch is performed at the next interrupt.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID of the caller (unused, because the flags of both CPUs are set) |

**Return value:** `E_OK` -- always succeeds

**Processing:**
1. `next_tsk_flag[0] = 1` (reschedule request to CPU 0)
2. `next_tsk_flag[1] = 1` (reschedule request to CPU 1)

**Called from:** `sys_wup_tsk()`, `iwup_tsk()`, `sched_timeout()`, and other system calls that involve task state changes

**Notes:**
- The argument `apic` is not referenced. The flags of both CPUs are always set. This is to make cross-CPU task wakeup possible.
- These flags are checked in `sched_next_tsk_check()` (in interrupt.c), which makes the actual `sched_do_next_tsk()` call.

**Concrete example: cross-CPU task wakeup**

The keyboard interrupt (IRQ1) is delivered only to CPU 0 via the PIC.
On the other hand, the keyboard task (Task 4) has affinity for CPU 1. In this case:

1. IRQ1 occurs on CPU 0 → `c_intr_irq1()` → `key_intr()`
2. Inside `key_intr()`, `ipsnd_dtq(0, 2, ch)` is called, storing the character in DTQ 2. Task 4, waiting in `rcv_dtq`, is changed from TTS_WAI → TTS_RDY
3. Inside `ipsnd_dtq()`, `sched_next_tsk(0)` → `next_tsk_flag[0] = next_tsk_flag[1] = 1`
4. At CPU 1's next APIC timer interrupt, `sched_next_tsk_check()` detects `next_tsk_flag[1] == 1`
5. `sched_do_next_tsk()` selects Task 4 (CPU 1 affinity, TTS_RDY) and switches tasks

If only `next_tsk_flag[0]` were set, CPU 1 would not reschedule,
and Task 4 could not wake up until another reschedule trigger next occurred on CPU 1.
By raising both flags, a reschedule is guaranteed
no matter which CPU the woken task has affinity for.

---

### sched_do_next_tsk

```c
ID sched_do_next_tsk(W apic);
```

**Overview:** Searches for the highest-priority RDY task that should run on the specified CPU, and swaps it with the current task.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID of the target CPU (0 or 1) |

**Return value:**
- Task ID -- the ID of the task to run next
- `E_ID` (-18) -- if no RDY task was found

**Processing:**
1. Acquire the `kernel_lk` spinlock
2. If the currently running task (`c_tskid[apic]`) is TTS_RUN, change it to TTS_RDY (preparation for preemption)
3. Scan each priority queue from priority 1 (highest) to TMAX_TPRI (16)
4. For the tasks in each queue:
   - Check that `tskstat == TTS_RDY` and `proc[tskid].cpu == apic` (CPU affinity matches)
   - If a task satisfying the conditions is found, change it to TTS_RUN and update `current_proc[apic]` and `c_tskid[apic]`
5. If no task was found, restore the original task's state to TTS_RUN
6. Release the `kernel_lk` spinlock

**Called from:** `sched_next_tsk_check()` (i386/interrupt.c). Called just before the restore in the interrupt handler.

**Notes:**
- Due to CPU affinity filtering, each CPU runs only the tasks assigned to it
- If the original task is in a state other than TTS_RUN (WAI, SUS, etc.), its state is not restored (managed by the was_run flag)
- If no RDY task is found, E_ID is returned and the caller continues running the current task. To prevent this situation, an idle_task is placed on each CPU.

---

### sched_timeout_ins

```c
void sched_timeout_ins(T_TIMEOUT* t);
```

**Overview:** Inserts a timeout element into the timeout chain. Managed with the delta-chain method.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `t` | `T_TIMEOUT*` | Timeout element to insert. Call after setting the timeout value in `t->delta` |

**Return value:** None (void)

**Processing:**
1. Scan the chain and determine the appropriate position based on the delta values
2. While scanning, subtract the delta values of preceding elements from `t->delta`
3. Adjust **only the entry immediately after** the insertion position with `tp->delta -= t->delta` (entries after that are relative to `tp`, so they need no change)
4. Insert into the doubly linked list

**Precondition:** caller holds `kernel_lk`

**Called from:** Wait processing with timeouts, such as `sys_tslp_tsk()`, `sys_twai_sem()`, `sys_dly_tsk()`

**Notes:**
- Delta-chain method: the delta of each element represents the time difference from the previous element. This makes it possible to manage the timeouts of all elements by decrementing only the head element
- On insertion, only the one entry immediately after is adjusted. Entries after that are relative to the immediately following entry, so they are unchanged

---

### sched_timeout_rem

```c
void sched_timeout_rem(T_TIMEOUT* t);
```

**Overview:** Removes an element from the timeout chain.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `t` | `T_TIMEOUT*` | Timeout element to remove |

**Return value:** None (void)

**Processing:**
1. Add the delta value to the following entry (`t->next->delta += t->delta`) to preserve the absolute expiration time
2. Remove `t` from the doubly linked list
3. Reset `t` to self-referencing (`t->next = t; t->prev = t`) to declare that it is out of the queue

**Precondition:** caller holds `kernel_lk`

**Called from:** Via `sched_timeout_rem_if_exist()`, as post-processing when a task is woken up before its timeout

---

### sched_timeout_rem_if_exist

```c
void sched_timeout_rem_if_exist(T_TIMEOUT* t);
```

**Overview:** Removes an element only if it exists in the timeout chain (conditional removal).

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `t` | `T_TIMEOUT*` | Timeout element to attempt to remove |

**Return value:** None (void)

**Processing:**
1. Self-reference check: if `t->next == t`, return immediately (not in the queue)
2. If it is in the queue, call `sched_timeout_rem(t)` to remove it

**Complexity:** O(1) (no scan needed thanks to the self-reference convention)

**Precondition:** caller holds `kernel_lk`

**Called from:** `sys_wup_tsk()`, `sys_psnd_dtq()`, `ipsnd_dtq()`, `sys_sig_sem()`, etc. -- safe removal in situations where it is unknown whether the task is in the timeout queue

**Notes:** Thanks to the self-reference convention of `tlink` (`t->next == t` = out of queue), unlike calling `sched_timeout_rem()` directly, this is safe even if the element is not in the queue.

---

### sched_timeout

```c
void sched_timeout(W apic, unsigned long delta);
```

**Overview:** Called on every timer tick; transitions timed-out tasks from WAI to RDY.

**Arguments:**

| Argument | Type | Description |
|------|----|------|
| `apic` | `W` | APIC ID of the calling CPU |
| `delta` | `unsigned long` | Elapsed time (number of ticks) |

**Return value:** None (void)

**Processing:**
1. Subtract `delta` from the delta value of the head element of the chain
2. Process **all entries** whose delta value has become 0 or less in a loop:
   a. Remove the entry from the list (propagate the residual delta by adding it to the next entry)
   b. Reset the entry to self-referencing
   c. Obtain the T_TSK pointer with the `tlink2tsk()` macro
   d. If the task is TTS_WAI:
      - If it is in an object wait queue (sem/flg/dtq), remove it with `wlink_rem()`
      - Set `E_TMOUT` in the task's EAX with `proc_set_return_value()`
      - Transition to TTS_RDY and insert into the ready queue with `sched_ins()`
   e. If the task is anything other than TTS_WAI (orphan entry): only remove it; the task state is not changed
3. If one or more tasks were woken up, issue a reschedule request with `sched_next_tsk()`

**Precondition:** caller holds `kernel_lk`

**Called from:** From the timer interrupt handler (PIT IRQ0 or APIC timer) via `timer_intr()`

**Notes:**
- Multiple entries can expire at the same time in the same tick (e.g., an entry inserted with delta=0). All of them are processed in a loop
- Orphan entries that are not TTS_WAI (e.g., the task state has already been changed) are only removed; the task state is not changed
- `E_TMOUT` is written to `pt_regs.eax` on the kernel stack by `proc_set_return_value()`, and returned to the task by `RESTORE_ALL` + `iret`

## Supplementary Notes

### Big Kernel Lock (BKL) Strategy

All kernel data structures, including the scheduler, are protected by a single spinlock, `kernel_lk` (Big Kernel Lock).

- Only `sched_do_next_tsk()` acquires/releases `kernel_lk` itself (because it is called via `intr_leave`)
- Other functions (`sched_ins`, `sched_rem`, `sched_hold_tsk`, `sched_timeout`, etc.) assume that the caller (`c_intr_syscall`, `c_intr_irq0`, `c_intr_irq1`, `c_intr_smp_timer1`) has already acquired `kernel_lk`
- `kernel_lk` is an `xchgl`-based spinlock (`smp_lock`/`smp_unlock`) and can be called even from Ring 3. `ccli`/`csti` are not needed
- A separate lock, `video_lk`, is used to protect VGA output (because ISRs call `printk` while holding `kernel_lk`, reacquiring `kernel_lk` would deadlock)

### How CPU Affinity Works

`sched_do_next_tsk()` checks `proc[tskid].cpu == apic` when selecting a task. The `proc_t.cpu` field is set as follows:

- Task 1, Task 5: cpu = 0 (BSP)
- Task 2, Task 6: cpu = 1 (AP)
- Tasks created dynamically with `proc_create()`: inherit the APIC ID of the creating CPU

### Role of next_tsk_flag

`next_tsk_flag[]` provides a request/response mechanism for rescheduling:

1. A system call or interrupt changes a task's state
2. `sched_next_tsk()` sets `next_tsk_flag` of both CPUs to 1
3. In the restore processing of the next interrupt (APIC timer, etc.), `sched_next_tsk_check()` checks the flag
4. If the flag is 1, call `sched_do_next_tsk()` to switch tasks
5. Clear the flag to 0

# sys_tsk -- Task Management System Calls

Target files: `kernel/sys_tsk.c`, `kernel/sys_tsk.h`

## Overview

Implementation of the task management system calls based on the Micro ITRON v4.0.0 specification. Provides operations such as creating, deleting, activating, and terminating tasks, state transitions, changing priority, wakeup/wait, suspend/resume, and referencing.

All public functions take `W apic` (APIC ID, already normalized to 0 or 1) as the first argument to identify the calling CPU. The ID of the currently running task is obtained with `c_tskid[apic]`.

## Constants and Macros

Task states (`include/itron.h`):

| Constant | Value | Meaning |
|------|-----|------|
| `TTS_NON` | 0x00 | Not created |
| `TTS_RUN` | 0x01 | Running |
| `TTS_RDY` | 0x02 | Ready |
| `TTS_WAI` | 0x04 | Waiting |
| `TTS_SUS` | 0x08 | Suspended |
| `TTS_WAS` | 0x0c | Waiting-suspended (WAI + SUS) |
| `TTS_DMT` | 0x10 | Dormant |

Queuing limits (`include/config.h`):

| Constant | Value |
|------|-----|
| `TMAX_ACTCNT` | 16 |
| `TMAX_WUPCNT` | 16 |
| `TMAX_SUSCNT` | 16 |
| `MAX_TSKID` | 16 |

Special constants:

| Constant | Value | Meaning |
|------|-----|------|
| `TSK_SELF` | 0 | Specifies the invoking task itself |
| `TPRI_INI` | 0 | Revert to the initial priority |

## Global Variables

| Variable | Type | Defined in | Description |
|------|-----|----------|------|
| `tsk[]` | `T_TSK[MAX_TSKID]` | `kernel/val.h` (extern) | Array of task control blocks |
| `c_tskid[]` | `ID[]` | `kernel/val.h` (extern) | ID of the currently running task, per CPU |
| `kernel_lk` | `unsigned long` | `kernel/sched.h` (extern) | Big Kernel Lock (already acquired by the caller) |

## Function Reference

### tsk_init

```c
void tsk_init(void)
```

**Overview:** Initializes all task control blocks.

**Arguments:** None

**Return value:** None

**Processing:**
1. Iterate from `tsk[0]` to `tsk[MAX_TSKID-1]`
2. Set each task's `wupcnt` to 0, `suscnt` to 0, and `tskstat` to `TTS_NON`

**Called from:** `itron_init()` (at kernel initialization)

**Notes:** Must be called before `proc_init()`. In the past, a bug occurred because the call order was reversed (proc_init created tasks first → tsk_init overwrote them).

---

### tsk_stat_change

```c
void tsk_stat_change(ID tskid, STAT s)
```

**Overview:** Changes a task's state directly (for initialization only).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `tskid` | `ID` | Task ID |
| `s` | `STAT` | State value to set |

**Return value:** None

**Processing:** Directly assigns `tsk[tskid].tskstat = s`.

**Called from:** Initialization process only.

**Notes:** No validation. Internal-only function.

---

### sys_cre_tsk

```c
ER sys_cre_tsk(W apic, ID tskid, T_CTSK* pk_ctsk)
```

**Overview:** Creates a task. Initializes the task control block and the process structure for the specified task ID.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID (0 or 1) |
| `tskid` | `ID` | Task ID (1-MAX_TSKID) |
| `pk_ctsk` | `T_CTSK*` | Task creation information packet |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID (out of range) |
| `E_OBJ` | Already exists (other than TTS_NON) |

**Processing:**
1. ID range check (1-MAX_TSKID)
2. If the state is not `TTS_NON`, `E_OBJ`
3. Create the process structure with `proc_create()`
4. If `tskatr` contains `TA_ACT`, set `TTS_RDY`; otherwise set `TTS_DMT`
5. Initialize the base priority and current priority with `itskpri`
6. Initialize `actcnt`, `wupcnt`, `suscnt` to 0
7. Copy the contents of `T_CTSK` to `tsk[tskid].ctsk` (used on restart)
8. Initialize the event flag, task exception, mutex, and overrun related fields

**Called from:** `sys_acre_tsk`, `sys_ext_tsk`, `sys_ter_tsk`, user code (`cre_tsk`)

**Notes:** `proc_create()` performs stack allocation and sets the CPU affinity (the caller's APIC ID).

---

### sys_acre_tsk

```c
ER_ID sys_acre_tsk(W apic, T_CTSK* pk_ctsk)
```

**Overview:** Creates a task by automatically assigning a free task ID.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `pk_ctsk` | `T_CTSK*` | Task creation information packet |

**Return value:**

| Value | Meaning |
|-----|------|
| Positive value | The assigned task ID |
| `E_NOID` | No free ID |
| Negative value | Error from `cre_tsk` |

**Processing:**
1. Search for a `TTS_NON` slot in order starting from `tsk[1]`
2. If found, call `cre_tsk(i, pk_ctsk)`
3. On success, return the task ID

**Called from:** User code (`acre_tsk`)

**Notes:** Note that it calls `cre_tsk()` internally, using the wrapper `cre_tsk()` rather than `sys_cre_tsk()`.

---

### sys_del_tsk

```c
ER sys_del_tsk(W apic, ID tskid)
```

**Overview:** Deletes a task in the dormant state.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Task not created |
| `E_OBJ` | Not TTS_DMT (cannot delete unless dormant) |

**Processing:**
1. ID and state check
2. Free the process structure with `proc_delete(tskid)`
3. Set `tskstat` to `TTS_NON`

**Called from:** `sys_exd_tsk`, user code (`del_tsk`)

---

### sys_act_tsk

```c
ER sys_act_tsk(W apic, ID tskid)
```

**Overview:** Activates a task in the dormant state. If it is already activated, the activation request is queued.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (0 = invoking task) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Task not created |
| `E_QOVR` | Activation request queuing overflow |

**Processing:**
1. If `tskid == 0`, replace it with `c_tskid[apic]`
2. If the state is not `TTS_DMT`:
   - If `actcnt < TMAX_ACTCNT`, increment `actcnt`
   - If the limit is exceeded, `E_QOVR`
3. If `TTS_DMT`:
   - Change the state to `TTS_RDY`
   - Insert into the ready queue with `sched_ins()`

**Called from:** `sys_iact_tsk`, `sys_sta_tsk`, `sys_ext_tsk`, `sys_ter_tsk`, user code (`act_tsk`)

**Notes:** Does not call `sched_next_tsk()`. It does not switch immediately to the activated task.

---

### sys_iact_tsk

```c
ER sys_iact_tsk(W apic, ID tskid)
```

**Overview:** `act_tsk` callable from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (0 not allowed) |

**Return value:** Same as `sys_act_tsk`. `E_ID` if `tskid == 0`.

**Processing:** After checking `tskid == 0`, delegates to `sys_act_tsk()`.

**Called from:** Interrupt handlers

---

### sys_can_act

```c
ER sys_can_act(W apic, ID tskid)
```

**Overview:** Returns the number of queued activation requests and clears the counter.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (0 = invoking task) |

**Return value:**

| Value | Meaning |
|-----|------|
| 0 or more | Number of activation requests that were queued |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Task not created |

**Processing:**
1. If `tskid == 0`, the invoking task
2. Save `actcnt`, clear it to 0, and return the saved value

**Called from:** User code (`can_act`)

---

### sys_sta_tsk

```c
ER sys_sta_tsk(W apic, ID tskid, VP_INT stacd)
```

**Overview:** Sets a start code (argument) for a task and activates it.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (0 not allowed) |
| `stacd` | `VP_INT` | Start argument for the task |

**Return value:** Same as `sys_act_tsk`. `E_OBJ` if `tskid == 0`.

**Processing:**
1. Set the argument with `proc_set_tsk_arg()`
2. Call `sys_act_tsk()`

**Called from:** User code (`sta_tsk`)

---

### sys_ext_tsk

```c
void sys_ext_tsk(W apic)
```

**Overview:** Terminates the invoking task. If activation requests remain, the task is recreated and reactivated.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |

**Return value:** None (does not return)

**Processing:**
1. Change the invoking task to `TTS_DMT` and remove it from the ready queue with `sched_rem()`
2. If `actcnt > 0`:
   - Decrement `actcnt`
   - Set `TTS_NON` → recreate with `sys_cre_tsk()` → reactivate with `sys_act_tsk()`
   - return (control is returned for the restart)
3. If `actcnt == 0`:
   - `TTS_NON` → recreate with `sys_cre_tsk()` → put back to `TTS_DMT`
   - Select the next task with `sched_next_tsk()`

**Called from:** User code (`ext_tsk`)

**Notes:** Even when `actcnt == 0`, the task is recreated and placed in `TTS_DMT`. The task itself does not disappear; it returns to the dormant state.

---

### sys_exd_tsk

```c
void sys_exd_tsk(W apic)
```

**Overview:** Terminates the invoking task and deletes it completely.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |

**Return value:** None (does not return)

**Processing:**
1. Remove from the ready queue with `sched_rem()`
2. Set `tskstat` to `TTS_NON`
3. Free the process structure with `proc_delete()`
4. Select the next task with `sched_next_tsk()`

**Called from:** User code (`exd_tsk`)

---

### sys_ter_tsk

```c
ER sys_ter_tsk(W apic, ID tskid)
```

**Overview:** Forcibly terminates another task. If activation requests remain, the task is recreated and reactivated.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (0 not allowed) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ILUSE` | tskid == 0 (specifying the invoking task is not allowed) |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Task not created |
| `E_OBJ` | Already dormant |

**Processing:**
1. Change the state to `TTS_DMT` and remove from the queue with `sched_rem()`
2. If `actcnt > 0`: decrement → recreate → reactivate
3. If `actcnt == 0`: recreate → dormant in `TTS_DMT`

**Called from:** User code (`ter_tsk`)

**Notes:** The comment says "must delete waiting queue", but removal from the wait queue is not implemented.

---

### sys_chg_pri

```c
ER sys_chg_pri(W apic, ID tskid, PRI tskpri)
```

**Overview:** Changes a task's current priority.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |
| `tskpri` | `PRI` | New priority (TPRI_INI = initial priority) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_PAR` | Invalid priority |

**Processing:**
1. If `TPRI_INI`, replace it with the initial priority (`ctsk.itskpri`)
2. If it differs from the current priority, remove from the queue with `sched_rem()`
3. Set the new priority
4. Insert into the queue of the new priority with `sched_ins()`

**Called from:** User code (`chg_pri`)

---

### sys_get_pri

```c
ER sys_get_pri(W apic, ID tskid, PRI* p_tskpri)
```

**Overview:** Gets a task's current priority.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |
| `p_tskpri` | `PRI*` | Where to store the priority |

**Return value:** `E_OK` or `E_ID`

**Processing:** Stores `tsk[tskid].tskpri` into `*p_tskpri`.

**Called from:** User code (`get_pri`)

---

### sys_slp_tsk

```c
ER sys_slp_tsk(W apic)
```

**Overview:** Puts the invoking task into the wakeup-waiting state.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |

**Return value:** `E_OK`

**Processing:**
1. If `wupcnt >= 1`: decrement and return immediately
2. Otherwise:
   - Remove from the ready queue with `sched_rem()`
   - Change the state to `TTS_WAI`
   - Select the next task with `sched_next_tsk()`

**Precondition:** caller holds `kernel_lk`

**Called from:** User code (`slp_tsk`), internally from semaphores, event flags, and data queues

**Notes:** It is also called internally from wait functions such as semaphores, and is used as a general-purpose mechanism for blocking a task.

---

### sys_tslp_tsk

```c
ER sys_tslp_tsk(W apic, TMO tmout)
```

**Overview:** Puts the invoking task into the wakeup-waiting state with a timeout.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tmout` | `TMO` | Timeout value |

**Return value:** `E_OK`

**Processing:**
1. Acquire the scheduler lock
2. If `wupcnt >= 1`: decrement and return immediately
3. Otherwise:
   - Set the timeout value in `tlink.delta`
   - Remove from the ready queue and change to `TTS_WAI`
   - Insert into the timeout queue with `sched_timeout_ins()`
   - Select the next task with `sched_next_tsk()`

**Called from:** User code (`tslp_tsk`), internally from semaphores, event flags, and data queues

**Notes:** No check for `TMO_POL` is performed (it is expected to be handled by the caller).

---

### sys_wup_tsk

```c
ER sys_wup_tsk(W apic, ID tskid)
```

**Overview:** Wakes up a task in the waiting state.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_NOEXS` | Task not created |
| `E_OBJ` | Dormant |
| `E_QOVR` | Wakeup request queuing overflow |

**Processing:**
1. Acquire the scheduler lock
2. If the target is not `TTS_WAI`:
   - `TTS_NON` → `E_NOEXS`
   - `TTS_DMT` → `E_OBJ`
   - Otherwise: increment `wupcnt` (with a limit check)
3. If `TTS_WAI`:
   - Change the state to `TTS_RDY`
   - wup to another task (flag==1): set the calling task to `TTS_RDY` as well, and insert the target into the ready queue
   - Remove from the timeout queue (if present)
   - Schedule with `sched_next_tsk()`

**Called from:** User code (`wup_tsk`)

**Notes:** When TSK_SELF is specified, `flag=0` and it enters the branch that does not insert into the ready queue.

---

### iwup_tsk

```c
ER iwup_tsk(W apic, ID tskid)
```

**Overview:** Wakes up a task from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID |

**Return value:** Same as `sys_wup_tsk`.

**Processing:**
1. Acquire the scheduler lock
2. If the target is not `TTS_WAI`: increment `wupcnt` (including error checks)
3. If `TTS_WAI`:
   - Change to `TTS_RDY`
   - Also set the currently running task to `TTS_RDY`
   - Insert into the ready queue with `sched_ins()`
   - Remove from the timeout queue
   - Call `sched_next_tsk()`

**Called from:** Keyboard interrupt handler (`key_intr`)

**Notes:** Because `sched_next_tsk()` sets `next_tsk_flag` of both CPUs, an IRQ1 that occurred on CPU 0 also causes the tasks on CPU 1 to switch at the next APIC timer interrupt.

---

### sys_can_wup

```c
ER_UINT sys_can_wup(W apic, ID tskid)
```

**Overview:** Returns the number of queued wakeup requests and clears the counter.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |

**Return value:** Number of wakeup requests, or `E_ID` / `E_NOEXS` / `E_OBJ`

**Processing:** Saves `wupcnt`, clears it to 0, and returns the saved value.

**Called from:** User code (`can_wup`)

---

### sys_rel_wai

```c
ER sys_rel_wai(W apic, ID tskid)
```

**Overview:** Forcibly releases a task from the waiting state.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF not allowed) |

**Return value:** `E_OK`, `E_OBJ`, `E_ID`, `E_NOEXS`

**Processing:**
1. If `TTS_WAI`:
   - Set the return value of the waiting service call with `proc_set_return_value(E_RLWAI)`
   - Remove from the object wait queue with `wlink_rem()`
   - Change to `TTS_RDY` and insert into the ready queue
2. If `TTS_WAS`:
   - Set the return value of the waiting service call with `proc_set_return_value(E_RLWAI)`
   - Remove from the object wait queue with `wlink_rem()`
   - Change to `TTS_SUS` (the suspended part is kept)

**Called from:** User code (`rel_wai`)

---

### sys_irel_wai

```c
ER sys_irel_wai(W apic, ID tskid)
```

**Overview:** Releases the waiting state from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`).

---

### sys_sus_tsk

```c
ER sys_sus_tsk(W apic, ID tskid)
```

**Overview:** Puts a task into the suspended state.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |

**Return value:** `E_OK`, `E_ID`, `E_NOEXS`, `E_OBJ`, `E_QOVR`

**Processing:**
1. Increment `suscnt` (limit check: `TMAX_SUSCNT`)
2. If the target is `TTS_RUN`: wait for a state change with a busy wait (up to 100000 iterations)
3. `TTS_RDY` → change to `TTS_SUS`
4. `TTS_WAI` → change to `TTS_WAS`
5. Remove from the ready queue with `sched_rem()`

**Called from:** User code (`sus_tsk`)

**Notes:** Suspending a task running on another CPU is a provisional implementation that waits for a state change with a busy wait. In the SMP environment, the timer handler needs to check `tskstat` and dispatch.

---

### sys_rsm_tsk

```c
ER sys_rsm_tsk(W apic, ID tskid)
```

**Overview:** Resumes a suspended task.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`).

---

### sys_frsm_tsk

```c
ER sys_frsm_tsk(W apic, ID tskid)
```

**Overview:** Forcibly resumes a suspended task (clears suscnt all at once).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`).

---

### sys_dly_tsk

```c
ER sys_dly_tsk(W apic, RELTIM dlytim)
```

**Overview:** Delays the invoking task for the specified time.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dlytim` | `RELTIM` | Delay time |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`; no actual delay).

**Notes:** The actual delay is not implemented.

---

### sys_ref_tsk

```c
ER sys_ref_tsk(W apic, ID tskid, T_RTSK* pk_rtsk)
```

**Overview:** References the detailed state of a task.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |
| `pk_rtsk` | `T_RTSK*` | Where to store the reference information |

**Return value:** `E_OK` or `E_ID`

**Processing:** Stores the following in the `T_RTSK` structure:
- `tskstat`: current state
- `tskpri`: current priority
- `tskbpri`: base priority
- `tskwait`: 0 (not implemented)
- `wobjid`: 0 (not implemented)
- `lefttmo`: 0 (not implemented)
- `actcnt`, `wupcnt`, `suscnt`

---

### sys_ref_tst

```c
ER sys_ref_tst(W apic, ID tskid, T_RTST* pk_rtst)
```

**Overview:** References only the state of a task (simplified version).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `tskid` | `ID` | Task ID (TSK_SELF = invoking task) |
| `pk_rtst` | `T_RTST*` | Where to store the reference information |

**Return value:** `E_OK` or `E_ID`

**Processing:** Stores `tskstat` and `tskwait` (always 0).

---

### sys_printf

```c
ER sys_printf(W apic, char** sp)
```

**Overview:** Calls the kernel's `printk2()` from a user task.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `sp` | `char**` | Format string and arguments to pass to `printk2` |

**Return value:** `E_OK`

**Processing:** Calls `printk2(sp)`.

**Called from:** User code (printf syscall, function code `TFN_EXD_PRINT`)

---

### tsk_dump

```c
void tsk_dump(void)
```

**Overview:** Prints the state of all active tasks for debugging.

**Arguments:** None

**Return value:** None

**Processing:** For every task that is not `TTS_NON`, prints its ID and `tskstat` with `printk`.

**Called from:** For debugging

---

### Task Exception Handler Related (declared in sys_tsk.h)

The following functions are declared in `sys_tsk.h`, but there is no implementation in `sys_tsk.c` (implemented in another file, or stubs):

| Function | Overview |
|------|------|
| `sys_def_tex(W, ID, T_DTEX*)` | Define task exception handling routine |
| `sys_ras_tex(W, ID, TEXPTN)` | Request task exception handling |
| `sys_iras_tex(W, ID, TEXPTN)` | Request task exception handling from an interrupt |
| `sys_dis_tex(W)` | Disable task exception handling |
| `sys_ena_tex(W)` | Enable task exception handling |
| `sys_sns_tex(W)` | Reference task exception handling disabled state |
| `sys_ref_tex(W, ID, T_RTEX*)` | Reference task exception handling state |

## Supplementary Notes

### Task State Transition Diagram

```
TTS_NON --[cre_tsk]--> TTS_DMT --[act_tsk]--> TTS_RDY <---> TTS_RUN
                          ^                      |              |
                          |                      v              v
                       [ext_tsk]              TTS_SUS       TTS_WAI
                       [ter_tsk]                 ^              |
                       [del_tsk]                 |              v
                                              TTS_WAS (WAI+SUS)
```

### Use of the Spinlock

All task management functions are protected by the Big Kernel Lock (`kernel_lk`). `kernel_lk` has already been acquired by the caller (`c_intr_syscall`, etc.), and no lock operations are performed inside each function. `iwup_tsk` is also called with `kernel_lk` already acquired by the ISR handler (`c_intr_irq1`, etc.).

### Restart Mechanism via actcnt

`sys_ext_tsk` and `sys_ter_tsk` automatically recreate and reactivate the task if `actcnt > 0` at task termination. The recreation uses the initial creation parameters saved in `tsk[].ctsk`.

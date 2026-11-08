# sys_ovr.c / sys_ovr.h

Target files: `kernel/sys_ovr.c`, `kernel/sys_ovr.h`

## Overview

System call implementation for the overrun handler. Provides a per-task execution time monitoring mechanism based on the Micro ITRON v4.0.0 specification.

An overrun handler is a handler that is called when the execution time of a specified task exceeds a specified value. A remaining execution time (`ovrtim`) is set per task and decremented on every timer interrupt. When it drops to 0 or below, the handler is called and monitoring stops automatically. This makes it possible to detect a particular task consuming excessive CPU time.

### Data Structure

Relevant fields of the task structure (`T_TSK`):

```c
typedef struct tsk {
    /* ... */
    ATR      ovratr;   /* overrun handler attribute */
    FP       ovrhdr;   /* handler function pointer */
    OVRTIM   ovrtim;   /* remaining execution time (countdown) */
    STAT     ovrstat;  /* monitoring state (TOVR_STA / TOVR_STP) */
    VP_INT   exinf;    /* extended information */
    /* ... */
} T_TSK;
```

### Constants

- `MAX_TSKID`: 16 (`include/config.h`)
- `TOVR_STA`: monitoring
- `TOVR_STP`: monitoring stopped
- `TSK_SELF`: specifies the invoking task itself

## Function Reference

### ovr_init

```c
void ovr_init(void)
```

**Summary:** Initialization for overrun handlers.

**Arguments:** None

**Return value:** None

**Processing:** Does nothing in the current implementation (empty function). The overrun-related fields of the task structure are initialized at task creation.

---

### sys_def_ovr

```c
ER sys_def_ovr(W apic, T_DOVR* pk_dovr)
```

**Summary:** Defines the overrun handler of the calling task.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID (calling CPU) |
| pk_dovr | T_DOVR* | Definition information packet (ovratr, ovrhdr) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |

**Processing:**
1. Set `pk_dovr->ovratr` into `ovratr` of the calling task (`c_tskid[apic]`)
2. Set `pk_dovr->ovrhdr` into `ovrhdr` of the calling task
3. Return E_OK

**Caveat:** Handler removal when `pk_dovr` is NULL is not implemented. In the ITRON specification, specifying NULL removes the handler.

---

### sys_sta_ovr

```c
ER sys_sta_ovr(W apic, ID tskid, OVRTIM ovrtim)
```

**Summary:** Starts overrun monitoring for the specified task.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| tskid | ID | Target task ID (TSK_SELF for the invoking task) |
| ovrtim | OVRTIM | Remaining execution time (number of ticks) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | Task ID out of range |

**Processing:**
1. If `TSK_SELF`, convert to the calling task ID
2. ID range check (1 ~ MAX_TSKID)
3. Set the specified value into the `ovrtim` field
4. Set `ovrstat = TOVR_STA` (monitoring)

---

### sys_stp_ovr

```c
ER sys_stp_ovr(W apic, ID tskid)
```

**Summary:** Stops overrun monitoring for the specified task.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| tskid | ID | Target task ID (TSK_SELF for the invoking task) |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | Task ID out of range |

**Processing:**
1. If `TSK_SELF`, convert to the calling task ID
2. ID range check
3. Set `ovrstat = TOVR_STP` (monitoring stopped)

---

### sys_ref_ovr

```c
ER sys_ref_ovr(W apic, ID tskid, T_ROVR* pk_rovr)
```

**Summary:** References the overrun handler state of the specified task.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID |
| tskid | ID | Target task ID (TSK_SELF for the invoking task) |
| pk_rovr | T_ROVR* | Destination for the reference information |

**Return value:**
| Value | Description |
|------|------|
| E_OK | Normal completion |
| E_ID | Task ID out of range |

**Processing:**
1. If `TSK_SELF`, convert to the calling task ID
2. ID range check
3. Set the current monitoring state into `ovrstat`
4. Set the remaining execution time (`ovrtim`) into `leftotm`

---

### ovr_intr

```c
void ovr_intr(W apic, unsigned long delta)
```

**Summary:** Called from the timer interrupt handler; updates the overrun time of the currently running task.

**Arguments:**
| Name | Type | Description |
|------|------|------|
| apic | W | APIC ID (CPU on which the interrupt occurred) |
| delta | unsigned long | Elapsed time (number of ticks) |

**Return value:** None (the implementation contains `return E_OK`, but the return type is `void`)

**Processing:**
1. Get the ID of the task currently running on the CPU where the interrupt occurred (`c_tskid[apic]`)
2. If that task's `ovrstat` is `TOVR_STA` (monitoring):
   - Subtract `delta` from `ovrtim`
   - If `ovrtim` becomes less than 0:
     - Set `ovrstat = TOVR_STP` (monitoring stopped)
     - Call the handler function: `(*tsk[tskid].ovrhdr)(tskid, tsk[tskid].exinf)`

## Notes

- Unlike the other timer handlers (`cyc_intr`, `alm_intr`), `ovr_intr` does not scan all objects but targets only the task currently running on the calling CPU. This is because overrun monitors "a task's execution time".
- After the handler is called, `ovrstat` is automatically set to `TOVR_STP`. To start monitoring again, `sys_sta_ovr` must be called. Unlike `alm_intr`, this correctly implements one-shot behavior.
- The handler runs in a non-task context (inside the timer interrupt handler). Blocking system calls cannot be used.
- The handler's arguments are `(tskid, exinf)`, so it can identify which task overran.
- `sys_def_ovr` does not define a handler globally but sets the handler individually for the calling task. In the ITRON specification there is one overrun handler for the whole system, but this implementation allows a different handler to be set per task.
- Even though the return type of `ovr_intr` is `void`, `return E_OK` is written, which may produce a compiler warning.
- In the SMP environment, `ovr_intr` is called on each CPU's timer interrupt, and only the task running on that CPU is monitored.

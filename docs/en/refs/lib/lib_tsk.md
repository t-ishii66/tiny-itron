# lib_tsk.c

Target file: `lib/lib_tsk.c`

## Overview

A file that provides the user library wrappers for the ITRON APIs related to task management. It includes task creation, deletion, activation and termination, priority changes, sleep/wakeup, wait release, suspension, delay, task exception handling, and an extended printf feature. Most functions call the kernel's system call handlers through `syscall()`. The sign-inverted value of the function code (TFN_xxx) defined in `itron.h` is passed as the first argument of `syscall()`.

## Function Reference

### Task Creation and Deletion

#### cre_tsk

```c
ER cre_tsk(ID tskid, T_CTSK* pk_ctsk);
```

**Overview:** Creates a task.

**Arguments:**
- `tskid` -- ID of the task to create
- `pk_ctsk` -- Pointer to the task creation packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CRE_TSK, tskid, pk_ctsk)`.

---

#### acre_tsk

```c
ER_ID acre_tsk(T_CTSK* pk_ctsk);
```

**Overview:** Creates a task with an automatically assigned task ID.

**Arguments:**
- `pk_ctsk` -- Pointer to the task creation packet

**Return value:** `ER_ID` -- The created task ID, or an error code

**Processing:** Calls `syscall(-TFN_ACRE_TSK, pk_ctsk)`.

---

#### del_tsk

```c
ER del_tsk(ID tskid);
```

**Overview:** Deletes a task.

**Arguments:**
- `tskid` -- ID of the task to delete

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEL_TSK, tskid)`.

---

### Task Control

#### act_tsk

```c
ER act_tsk(ID tskid);
```

**Overview:** Activates a task.

**Arguments:**
- `tskid` -- ID of the task to activate

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ACT_TSK, tskid)`.

---

#### iact_tsk

```c
ER iact_tsk(ID tskid);
```

**Overview:** Task activation for interrupt context.

**Arguments:**
- `tskid` -- ID of the task to activate

**Return value:** `ER` -- Error code

**Processing:** **Calls `sys_iact_tsk(0, tskid)` directly** (not via syscall). 0 is hard-coded as the APIC ID.

**Special notes:** Unlike the other functions, it calls the kernel function directly without using the syscall trap. It assumes it is used from within an interrupt handler (already in Ring 0).

---

#### can_act

```c
ER_UINT can_act(ID tskid);
```

**Overview:** Cancels a task's activation requests and returns the number of activation requests that had been queued.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER_UINT` -- Number of activation requests that had been queued, or an error code

**Processing:** Calls `syscall(-TFN_CAN_ACT, tskid)`.

---

#### sta_tsk

```c
ER sta_tsk(ID tskid, VP_INT stacd);
```

**Overview:** Activates a task with a start code.

**Arguments:**
- `tskid` -- ID of the task to activate
- `stacd` -- Start code passed to the task

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_STA_TSK, tskid, stacd)`.

---

#### ext_tsk

```c
void ext_tsk(void);
```

**Overview:** Terminates the invoking task.

**Arguments:** None

**Return value:** None (declared void, but internally it returns the return value of syscall)

**Processing:** Calls `syscall(-TFN_EXT_TSK)`.

---

#### exd_tsk

```c
void exd_tsk(void);
```

**Overview:** Terminates and deletes the invoking task.

**Arguments:** None

**Return value:** None

**Processing:** Calls `syscall(-TFN_EXD_TSK)`.

---

#### ter_tsk

```c
ER ter_tsk(ID tskid);
```

**Overview:** Forcibly terminates a task.

**Arguments:**
- `tskid` -- ID of the task to forcibly terminate

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TER_TSK, tskid)`.

---

### Priority

#### chg_pri

```c
ER chg_pri(ID tskid, PRI tskpri);
```

**Overview:** Changes a task's priority.

**Arguments:**
- `tskid` -- Target task ID
- `tskpri` -- New priority

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_CHG_PRI, tskid, tskpri)`.

---

#### get_pri

```c
ER get_pri(ID tskid, PRI* p_tskpri);
```

**Overview:** Gets a task's priority.

**Arguments:**
- `tskid` -- Target task ID
- `p_tskpri` -- Pointer to where the priority is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_GET_PRI, tskid, p_tskpri)`.

---

### Task State Reference

#### ref_tsk

```c
ER ref_tsk(ID tskid, T_RTSK* pk_rtsk);
```

**Overview:** References a task's detailed state.

**Arguments:**
- `tskid` -- Target task ID
- `pk_rtsk` -- Pointer to where the task state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_TSK, tskid, pk_rtsk)`.

---

#### ref_tst

```c
ER ref_tst(ID tskid, T_RTST* pk_rtst);
```

**Overview:** References a task's simplified state.

**Arguments:**
- `tskid` -- Target task ID
- `pk_rtst` -- Pointer to where the task state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_TST, tskid, pk_rtst)`.

---

### Sleep/Wakeup

#### slp_tsk

```c
ER slp_tsk(void);
```

**Overview:** Puts the invoking task into the waiting-for-wakeup state (wait forever).

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SLP_TSK)`.

---

#### tslp_tsk

```c
ER tslp_tsk(TMO tmout);
```

**Overview:** Puts the invoking task into the waiting-for-wakeup state with a timeout.

**Arguments:**
- `tmout` -- Timeout value (milliseconds)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_TSLP_TSK, tmout)`.

---

#### wup_tsk

```c
ER wup_tsk(ID tskid);
```

**Overview:** Wakes up a task.

**Arguments:**
- `tskid` -- ID of the task to wake up

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_WUP_TSK, tskid)`.

---

#### iwup_tsk (commented out)

```c
#if 0
ER iwup_tsk(ID tskid);
#endif
```

**Overview:** Task wakeup for interrupt context.

**Processing:** Disabled with `#if 0`. When enabled, it is intended to call `sys_iwup_tsk(tskid)` directly.

---

#### can_wup

```c
ER_UINT can_wup(ID tskid);
```

**Overview:** Cancels a task's wakeup requests and returns the number of wakeup requests that had been queued.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER_UINT` -- Number of wakeup requests that had been queued, or an error code

**Processing:** Calls `syscall(-TFN_CAN_WUP, tskid)`.

---

### Wait Release

#### rel_wai

```c
ER rel_wai(ID tskid);
```

**Overview:** Forcibly releases a task from the waiting state.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REL_WAI, tskid)`.

---

#### irel_wai (stub)

```c
ER irel_wai(ID tskid);
```

**Overview:** Wait release for interrupt context.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** None (indeterminate value)

**Processing:** The function body is empty. A call to `sys_irel_wai()` enclosed in `#if 0` is commented out.

---

### Suspension

#### sus_tsk

```c
ER sus_tsk(ID tskid);
```

**Overview:** Puts a task into the suspended state.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_SUS_TSK, tskid)`.

---

#### rsm_tsk

```c
ER rsm_tsk(ID tskid);
```

**Overview:** Releases a task from suspension.

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_RSM_TSK, tskid)`.

---

#### frsm_tsk

```c
ER frsm_tsk(ID tskid);
```

**Overview:** Forcibly releases a task from suspension (regardless of the nesting count).

**Arguments:**
- `tskid` -- Target task ID

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_FRSM_TSK, tskid)`.

---

### Delay

#### dly_tsk

```c
ER dly_tsk(RELTIM dlytim);
```

**Overview:** Delays the invoking task for the specified time.

**Arguments:**
- `dlytim` -- Delay time (relative time)

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DLY_TSK, dlytim)`.

**Note:** On the kernel side, `sys_dly_tsk` delegates to `sys_tslp_tsk` to perform the actual delay. E_OK is returned when the timeout expires.

---

### Task Exception Handling

#### def_tex

```c
ER def_tex(ID tskid, T_DTEX* pk_dtex);
```

**Overview:** Defines a task exception handling routine.

**Arguments:**
- `tskid` -- Target task ID
- `pk_dtex` -- Pointer to the exception handling definition packet

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DEF_TEX, tskid, pk_dtex)`.

---

#### ras_tex

```c
ER ras_tex(ID tskid, TEXPTN rasptn);
```

**Overview:** Requests task exception handling.

**Arguments:**
- `tskid` -- Target task ID
- `rasptn` -- Exception pattern to request

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_RAS_TEX, tskid, rasptn)`.

---

#### dis_tex

```c
ER dis_tex(void);
```

**Overview:** Disables task exception handling.

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_DIS_TEX)`.

---

#### ena_tex

```c
ER ena_tex(void);
```

**Overview:** Enables task exception handling.

**Arguments:** None

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_ENA_TEX)`.

---

#### sns_tex

```c
BOOL sns_tex(void);
```

**Overview:** References the disabled state of task exception handling.

**Arguments:** None

**Return value:** `BOOL` -- `TRUE`: exceptions disabled, `FALSE`: exceptions enabled

**Processing:** Calls `syscall(-TFN_SNS_TEX)`.

---

#### ref_tex

```c
ER ref_tex(ID tskid, T_RTEX* pk_rtex);
```

**Overview:** References the state of task exception handling.

**Arguments:**
- `tskid` -- Target task ID
- `pk_rtex` -- Pointer to where the exception state packet is stored

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_REF_TEX, tskid, pk_rtex)`.

---

### Extended Features

#### printf

```c
ER printf(char *s, ...);
```

**Overview:** Outputs a string via the kernel (an extension outside the ITRON standard).

**Arguments:**
- `s` -- Format string
- `...` -- Variable arguments

**Return value:** `ER` -- Error code

**Processing:** Calls `syscall(-TFN_EXD_PRINT, &s)`. By passing the address of the variable arguments (`&s`) to the kernel, the kernel side accesses the arguments on the stack.

## Notes

- 32 functions in total (including the commented-out `iwup_tsk`).
- `iact_tsk` is the only function that calls the kernel function `sys_iact_tsk` directly, and 0 is hard-coded as the APIC ID.
- `iwup_tsk` is disabled with `#if 0`.
- `irel_wai` is a stub with an empty function body.
- `ext_tsk` and `exd_tsk` have a `void` return value, but internally they do `return syscall(...)` (this may produce a compiler warning).

# sys_flg -- Event Flag Management System Calls

Target files: `kernel/sys_flg.c`, `kernel/sys_flg.h`

## Overview

Implementation of the event flag management system calls based on the Micro ITRON v4.0.0 specification. Provides the operations of creating, deleting, setting, clearing, waiting on, polling, waiting with a timeout on, and referencing event flags.

An event flag manages its state with a bit pattern (`FLGPTN`, 32 bits) and supports two wait modes: AND wait (all bits match) or OR wait (any bit matches).

Every public function takes `W apic` (APIC ID, already normalized to 0 or 1) as its first argument.

## Constants and Macros

Event flag attributes (`include/itron.h`):

| Constant | Value | Meaning |
|------|-----|------|
| `TA_TFIFO` | 0x00 | Manage the wait queue in FIFO order |
| `TA_TPRI` | 0x01 | Manage the wait queue in task priority order |
| `TA_WSGL` | 0x00 | Only a single task is allowed to wait |
| `TA_WMUL` | 0x02 | Multiple tasks are allowed to wait |
| `TA_CLR` | 0x04 | Automatically clear the flag pattern when the condition is met |

Wait modes:

| Constant | Value | Meaning |
|------|-----|------|
| `TWF_ANDW` | 0x00 | AND wait (all bits match) |
| `TWF_ORW` | 0x01 | OR wait (any bit matches) |

Configuration limits (`include/config.h`):

| Constant | Value |
|------|-----|
| `MAX_FLGID` | 16 |
| `TBIT_FLGPTN` | 32 |

## Global Variables

| Variable | Type | Defined in | Description |
|------|-----|----------|------|
| `flg[]` | `T_FLG[MAX_FLGID]` | `kernel/val.h` (extern) | Event flag management block array |
| `kernel_lk` | `unsigned long` | `kernel/sched.h` (extern) | Big Kernel Lock (already acquired by the caller) |

### T_FLG Structure (kernel/types.h)

```c
typedef struct t_flg {
    T_LINK      wlink;      /* wait queue (doubly linked list) */
    ATR         flgatr;     /* flag attribute */
    FLGPTN      flgptn;     /* current flag bit pattern */
    FLGPTN      iflgptn;    /* initial flag bit pattern */
    STAT        act;        /* active state (0: not created, 1: created) */
} T_FLG;
```

### Event Flag Related Fields in T_TSK

```c
FLGPTN*     p_flgptn;   /* destination for the flag pattern when the condition is met */
FLGPTN      waiptn;      /* wait bit pattern */
MODE        wfmode;      /* wait mode (TWF_ANDW / TWF_ORW) */
```

## Function Reference

### flg_init

```c
void flg_init(void)
```

**Summary:** Initializes all event flag management blocks.

**Arguments:** None

**Return value:** None

**Processing:**
1. Iterate from `flg[0]` to `flg[MAX_FLGID]`
2. Initialize each flag's `wlink` as self-referencing (empty list)
3. Set `act` to 0 (not created)

**Called from:** `itron_init()` (at kernel initialization)

---

### sys_cre_flg

```c
ER sys_cre_flg(W apic, ID flgid, T_CFLG* pk_cflg)
```

**Summary:** Creates an event flag.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID (1–MAX_FLGID) |
| `pk_cflg` | `T_CFLG*` | Flag creation information packet |

T_CFLG structure:

```c
typedef struct t_cflg {
    ATR     flgatr;     /* flag attribute */
    FLGPTN  iflgptn;    /* initial bit pattern */
} T_CFLG;
```

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID (out of range) |
| `E_OBJ` | Already created |

**Processing:**
1. ID range check
2. If `act != 0`, `E_OBJ`
3. Set `flgatr`
4. Initialize both `flgptn` and `iflgptn` with `pk_cflg->iflgptn`
5. Set `act = 1`

**Precondition:** caller holds `kernel_lk`

**Called from:** User code (`cre_flg`)

---

### sys_acre_flg

```c
ER_ID sys_acre_flg(W apic, T_CFLG* pk_cflg)
```

**Summary:** Creates a flag with an automatically assigned free event flag ID.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `pk_cflg` | `T_CFLG*` | Flag creation information packet |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`). Automatic ID assignment is not implemented.

---

### sys_del_flg

```c
ER sys_del_flg(W apic, ID flgid)
```

**Summary:** Deletes an event flag. If there are waiting tasks, all of them are woken up with `E_DLT`.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Flag not created |

**Processing:**
1. Acquire the spinlock
2. ID and existence check
3. Walk the wait queue, and for every waiting task:
   - Change `tskstat` to `TTS_RDY`
   - Insert into the ready queue with `sched_ins()`
   - Set `E_DLT` into `proc->reg[EAX]`
4. Reset the wait queue to empty
5. Set `act = 0`

**Called from:** User code (`del_flg`)

---

### sys_set_flg

```c
ER sys_set_flg(W apic, ID flgid, FLGPTN setptn)
```

**Summary:** Sets (ORs) the bit pattern of an event flag. Wakes up waiting tasks whose condition is met.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `setptn` | `FLGPTN` | Bit pattern to set |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Flag not created |

**Processing:**
1. Acquire the spinlock
2. Combine the bits by OR with `flgptn |= setptn`
3. Walk the wait queue and evaluate the condition for each task:
   - **AND wait** (`TWF_ANDW`): the condition is met when `waiptn == flgptn` (all bits match)
   - **OR wait** (`TWF_ORW`): the condition is met when `waiptn & flgptn` (any bit matches)
4. If the condition is met:
   - Change `tskstat` to `TTS_RDY`
   - Insert into the ready queue with `sched_ins()`
   - Set `E_OK` into `proc->reg[EAX]`
   - Store the current flag pattern into the task's `p_flgptn`
   - With the `TA_CLR` attribute, clear to `flgptn = 0` and end the walk

**Called from:** User code (`set_flg`)

**Caveats:**
- The AND wait check is an exact match using `waiptn == flgptn`, which may differ from the ITRON specification's `(waiptn & flgptn) == waiptn` (whether all the specified bits are set).
- If the `TA_CLR` attribute is set, the flag is cleared to 0 on the first condition match, and subsequent waiting tasks are not woken up.

---

### sys_iset_flg

```c
ER sys_iset_flg(W apic, ID flgid, FLGPTN setptn)
```

**Summary:** Sets an event flag from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `setptn` | `FLGPTN` | Bit pattern to set |

**Return value:** `E_OK`

**Processing:** Currently a stub implementation (only returns `E_OK`).

---

### sys_clr_flg

```c
ER sys_clr_flg(W apic, ID flgid, FLGPTN clrptn)
```

**Summary:** Clears (ANDs) the bit pattern of an event flag.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `clrptn` | `FLGPTN` | Clear pattern (AND mask) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Flag not created |

**Processing:**
1. Acquire the spinlock
2. AND operation with `flgptn &= clrptn`

**Called from:** User code (`clr_flg`)

**Caveats:** The positions where `clrptn` has a 0 bit are cleared. For example, if `clrptn = 0xFFFFFFF0`, the lower 4 bits are cleared.

---

### sys_wai_flg

```c
ER sys_wai_flg(W apic, ID flgid, FLGPTN waiptn, MODE wfmode, FLGPTN* p_flgptn)
```

**Summary:** Waits on an event flag with a forever wait.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `waiptn` | `FLGPTN` | Wait bit pattern |
| `wfmode` | `MODE` | Wait mode (TWF_ANDW / TWF_ORW) |
| `p_flgptn` | `FLGPTN*` | Destination for the flag pattern when the condition is met |

**Return value:** Same as the return value of `sys_twai_flg`.

**Processing:** Delegates to `sys_twai_flg(apic, flgid, waiptn, wfmode, p_flgptn, TMO_FEVR)`.

**Called from:** User code (`wai_flg`)

---

### sys_pol_flg

```c
ER sys_pol_flg(W apic, ID flgid, FLGPTN waiptn, MODE wfmode, FLGPTN* p_flgptn)
```

**Summary:** Checks an event flag by polling (non-blocking).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `waiptn` | `FLGPTN` | Wait bit pattern |
| `wfmode` | `MODE` | Wait mode |
| `p_flgptn` | `FLGPTN*` | Destination for the flag pattern when the condition is met |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Condition met |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Flag not created |
| `E_TMOUT` | Condition not met |

**Processing:**
1. Acquire the spinlock
2. Evaluate the condition:
   - AND wait: met when `waiptn == flgptn`
   - OR wait: met when `waiptn & flgptn`
3. Condition met:
   - Store the current flag pattern into `p_flgptn`
   - With the `TA_CLR` attribute, clear to `flgptn = 0`
4. Condition not met: `E_TMOUT`

**Called from:** User code (`pol_flg`)

---

### sys_twai_flg

```c
ER sys_twai_flg(W apic, ID flgid, FLGPTN waiptn, MODE wfmode,
                FLGPTN* p_flgptn, TMO tmout)
```

**Summary:** Waits on an event flag with a timeout.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `waiptn` | `FLGPTN` | Wait bit pattern |
| `wfmode` | `MODE` | Wait mode |
| `p_flgptn` | `FLGPTN*` | Destination for the flag pattern when the condition is met |
| `tmout` | `TMO` | Timeout value |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Condition met (immediately, or woken up after waiting) |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Flag not created |
| `E_ILUSE` | With the TA_WSGL attribute, another task is already waiting |
| `E_TMOUT` | Polling failed |

**Processing:**
1. Acquire the spinlock
2. Immediate condition check (AND/OR):
   - Met → store into `p_flgptn`, clear if `TA_CLR`, return `E_OK`
3. If the `TA_WSGL` attribute (single wait) is set and a task is already in the wait queue: `E_ILUSE`
4. If `TMO_POL`, `E_TMOUT`
5. Set the task's wait information:
   - `tsk[].waiptn = waiptn`
   - `tsk[].wfmode = wfmode`
   - `tsk[].p_flgptn = p_flgptn`
6. Insert into the wait queue:
   - `TA_TFIFO` → FIFO order with `ins_fifo()`
   - Otherwise → priority order with `ins_pri()`
7. `TMO_FEVR` → forever wait with `sys_slp_tsk()`
8. Timeout specified → wait with a timeout using `sys_tslp_tsk()`

**Called from:** `sys_wai_flg`, user code (`twai_flg`)

**Caveats:**
- The `TA_WSGL` check is done not by checking whether the wait queue is empty but with `flgatr & TA_WSGL`. Since `TA_WSGL == 0`, this condition is always false, and in effect the `TA_WSGL` restriction does not work. The intent seems to be that the restriction applies when `TA_WMUL` is not set in the flag attribute.
- When a task is woken up from waiting, storing the flag pattern is done on the `sys_set_flg()` side.

---

### sys_ref_flg

```c
ER sys_ref_flg(W apic, ID flgid, T_RFLG* pk_rflg)
```

**Summary:** References the state of an event flag.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `flgid` | `ID` | Event flag ID |
| `pk_rflg` | `T_RFLG*` | Destination for the reference information |

T_RFLG structure:

```c
typedef struct t_rflg {
    ID      wtskid;     /* task ID at the head of the wait queue */
    FLGPTN  flgptn;     /* current flag bit pattern */
} T_RFLG;
```

**Return value:** `E_OK`, `E_ID`, `E_NOEXS`

**Processing:**
1. Acquire the spinlock
2. If the wait queue is empty, `wtskid = TSK_NONE`
3. If not empty, set the ID of the first task
4. Set the current `flgptn`

**Called from:** User code (`ref_flg`)

## Notes

### About the AND Wait Check

In the current implementation, the AND wait condition check is `waiptn == flgptn` (exact match). In the ITRON specification, `(waiptn & flgptn) == waiptn` (all the specified bits are set) is the correct check. Note that in the current implementation, the condition is not met if bits other than the wait pattern are set.

### Implementation of TA_WSGL

Since `TA_WSGL` has the value 0x00, `flgatr & TA_WSGL` is always 0 (false). The `TA_WSGL` check in `sys_twai_flg` may not be working as intended. It seems it should correctly be checked with `!(flgatr & TA_WMUL)`.

### Mutual Exclusion

All event flag operations are protected by the Big Kernel Lock (`kernel_lk`). `kernel_lk` has already been acquired by the caller (`c_intr_syscall`, etc.), and no lock operations are performed inside the event flag functions.

### Notifying the Flag Pattern When the Condition Is Met

When a waiting task is woken up, the flag pattern is written back inside `sys_set_flg()` through the task's `p_flgptn` pointer. This pointer is a user-space address saved in the task structure by `sys_twai_flg()`.

# sys_dtq -- Data Queue Management System Calls

Target files: `kernel/sys_dtq.c`, `kernel/sys_dtq.h`

## Overview

Implementation of the data queue management system calls based on the Micro ITRON v4.0.0 specification. Provides the operations to create, delete, send to, receive from, poll, operate with a timeout on, force-send to, and reference data queues.

Data queues are implemented as ring buffers, managed by a read pointer (`r`) and a write pointer (`w`). Each entry stores one piece of data of type `VW` (32-bit pointer). A data queue has two wait queues: a send-wait queue (`wlink_w`) and a receive-wait queue (`wlink_r`).

All public functions take `W apic` (APIC ID, already normalized to 0 or 1) as the first argument.

## Constants and Macros

Data queue attributes (`include/itron.h`):

| Constant | Value | Meaning |
|------|-----|------|
| `TA_TFIFO` | 0x00 | Manage the wait queue in FIFO order |
| `TA_TPRI` | 0x01 | Manage the wait queue in task priority order |

Configuration limits (`include/config.h`):

| Constant | Value |
|------|-----|
| `MAX_DTQID` | 16 |

## Global Variables

| Variable | Type | Defined in | Description |
|------|-----|----------|------|
| `dtq[]` | `T_DTQ[MAX_DTQID]` | `kernel/val.h` (extern) | Array of data queue control blocks |

### T_DTQ Structure (kernel/types.h)

```c
typedef struct t_dtq {
    T_LINK      wlink_w;        /* send-wait queue */
    T_LINK      wlink_r;        /* receive-wait queue */
    ATR         dtqatr;         /* data queue attribute */
    UINT        dtqcnt;         /* data queue capacity (number of entries) */
    VP          dtq;            /* ring buffer start address */
    STAT        act;            /* active state (0: not created, 1: created) */
    STAT        dtq_alloc;      /* memory allocation by the kernel (1: kernel-allocated) */
    VW          r;              /* read pointer (ring buffer) */
    VW          w;              /* write pointer (ring buffer) */
} T_DTQ;
```

### Data-Queue-Related Fields in T_TSK

```c
VP_INT      data;       /* data held while waiting to send */
VP_INT*     p_data;     /* pointer to where data is stored while waiting to receive */
```

### Ring Buffer Structure

```
dtq (start)                                    dtq + dtqcnt
    |                                               |
    v                                               v
    +---+---+---+---+---+---+---+---+
    |   |   | D | D | D |   |   |   |
    +---+---+---+---+---+---+---+---+
              ^           ^
              |           |
              r           w
```

- When `r == w`: the buffer is empty
- When `(w + 1) % dtqcnt == r`: the buffer is full
- Each entry is of type `VW` (unsigned long pointer) (4 bytes)
- The pointers are managed as type `VW` (word pointers, not byte addresses)

## Function Reference

### dtq_init

```c
void dtq_init(void)
```

**Overview:** Initializes all data queue control blocks.

**Arguments:** None

**Return value:** None

**Processing:**
1. Iterate from `dtq[1]` to `dtq[MAX_DTQID-1]`
2. Initialize the send-wait queue (`wlink_w`) and the receive-wait queue (`wlink_r`) to self-referencing (empty lists)
3. Set `act` to 0 (not created)

**Called from:** `itron_init()` (at kernel initialization)

**Notes:** The loop starts at index 1 (`i = 1`). Index 0 is not initialized.

---

### sys_cre_dtq

```c
ER sys_cre_dtq(W apic, ID dtqid, T_CDTQ* pk_cdtq)
```

**Overview:** Creates a data queue.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID (1-MAX_DTQID) |
| `pk_cdtq` | `T_CDTQ*` | Data queue creation information packet |

T_CDTQ structure:

```c
typedef struct t_cdtq {
    ATR     dtqatr;     /* data queue attribute */
    UINT    dtqcnt;     /* data capacity */
    VP      dtq;        /* buffer start address (NULL: allocated by the kernel) */
} T_CDTQ;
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
3. Set `act = 1`
4. Set `dtqatr`, `dtqcnt`
5. Buffer allocation:
   - `pk_cdtq->dtq` is NULL → kernel allocation with `kmem_alloc(sizeof(VW) * dtqcnt)` (Supervisor page), `dtq_alloc = 1`
   - Not NULL → use the user-provided buffer, `dtq_alloc = 0`
6. Cast both `r` and `w` to the buffer start (`(VW)dtq[dtqid].dtq`)

**Called from:** User code (`cre_dtq`)

**Notes:** `r` and `w` are cast to type `VW` (`unsigned long*`). Pointer arithmetic is done in units of `VW` (4 bytes).

---

### sys_acre_dtq

```c
ER_ID sys_acre_dtq(W apic, T_CDTQ* pk_cdtq)
```

**Overview:** Creates a data queue by automatically assigning a free data queue ID.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `pk_cdtq` | `T_CDTQ*` | Data queue creation information packet |

**Return value:** `E_OK`

**Processing:**
1. Scan from `dtq[1]` to `dtq[MAX_DTQID]` looking for an unused entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_dtq(apic, i, pk_cdtq)`
3. On success, return the assigned ID
4. If no free entry is found, return an error

---

### sys_del_dtq

```c
ER sys_del_dtq(W apic, ID dtqid)
```

**Overview:** Deletes a data queue. If there are waiting tasks, all of them are woken up with `E_DLT`.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |

**Return value:** `E_OK`

**Processing:**
1. ID range check, existence check
2. Scan the receive-wait queue (`wlink_r`):
   - Remove each waiting task's `tlink` from the timeout queue with `sched_timeout_rem_if_exist()`
   - Change the task to `TTS_RDY`
   - Set the return value with `proc_set_return_value(t->proc, E_DLT)`
   - Insert into the ready queue with `sched_ins()`
3. Scan the send-wait queue (`wlink_w`): wake up all waiting tasks in the same way
4. Reset both wait queues to empty
5. If `dtq_alloc == 1`, free the buffer with `kmem_free()`
6. Set `act = 0`

**Called from:** User code (`del_dtq`)

---

### sys_snd_dtq

```c
ER sys_snd_dtq(W apic, ID dtqid, VP_INT data)
```

**Overview:** Sends to a data queue with blocking.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send (32-bit integer or pointer) |

**Return value:** Same as the return value of `sys_tsnd_dtq`.

**Processing:** Delegates to `sys_tsnd_dtq(apic, dtqid, data, TMO_FEVR)`.

**Called from:** User code (`snd_dtq`)

---

### sys_psnd_dtq

```c
ER sys_psnd_dtq(W apic, ID dtqid, VP_INT data)
```

**Overview:** Sends to a data queue by polling (non-blocking).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion (send succeeded) |
| `E_TMOUT` | Buffer full |

**Processing:**
1. Compute the next write position (`next_w = w + 1`, wrapping back to the start if at the end)
2. If a receive-waiting task exists:
   - Remove the tlink from the timeout queue with `sched_timeout_rem_if_exist()`
   - Remove from the wait queue with `wlink_rem()`
   - Change the task to `TTS_RDY`
   - Write the data to the task's `p_data`
   - Insert into the ready queue with `sched_ins()`
3. If there is no receive-waiting task:
   - If `next_w == r` (buffer full), `E_TMOUT`
   - If there is space, write to the buffer and advance `w`

**Called from:** User code (`psnd_dtq`)

---

### ipsnd_dtq

```c
ER ipsnd_dtq(W apic, ID dtqid, VP_INT data)
```

**Overview:** Sends to a data queue from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_TMOUT` | Buffer full |

**Processing:**
1. Compute the next write position (including wraparound)
2. If a receive-waiting task exists:
   - Remove the tlink from the timeout queue with `sched_timeout_rem_if_exist()`
   - Remove from the wait queue with `wlink_rem()`
   - Change the task to `TTS_RDY`
   - Write the data to the task's `p_data`
   - Insert into the ready queue with `sched_ins()`
   - Call `sched_next_tsk(apic)` (immediate scheduling)
3. If the buffer is full, `E_TMOUT`
4. If there is space, write to the buffer

**Called from:** Keyboard interrupt handler, etc.

**Notes:** The main difference from `sys_psnd_dtq` is that `sched_next_tsk()` is called after waking up the receive-waiting task. This causes a task switch to occur immediately from the interrupt context.

---

### sys_tsnd_dtq

```c
ER sys_tsnd_dtq(W apic, ID dtqid, VP_INT data, TMO tmout)
```

**Overview:** Sends to a data queue with a timeout.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send |
| `tmout` | `TMO` | Timeout value |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_TMOUT` | Polling failure (with TMO_POL) |

**Processing:**
1. Compute the next write position
2. If a receive-waiting task exists:
   - Remove the tlink with `sched_timeout_rem_if_exist()`, pass the data directly, and wake it up (without going through the buffer)
3. If the buffer is full:
   - If `TMO_POL`, `E_TMOUT`
   - Insert the task into the wait queue (`wlink_w`):
     - `TA_TFIFO` → FIFO order with `ins_fifo()`
     - Otherwise → priority order with `ins_pri()`
   - Save the data to send in `tsk[].data`
   - `TMO_FEVR` → wait forever with `sys_slp_tsk()`
   - Timeout specified → `sys_tslp_tsk()`
4. If there is space in the buffer: write to the buffer and advance `w`

**Called from:** `sys_snd_dtq`, user code (`tsnd_dtq`)

**Notes:** When entering the send wait, the data is saved in `tsk[].data`. The processing that takes out this data and writes it to the buffer when space becomes available in the buffer is expected to be done on the receiving side.

---

### sys_fsnd_dtq

```c
ER sys_fsnd_dtq(W apic, ID dtqid, VP_INT data)
```

**Overview:** Force-sends to a data queue. If the buffer is full, the oldest data is discarded and the write is done.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send |

**Return value:** `E_OK`

**Processing:**
1. Compute the next write position
2. If a receive-waiting task exists: remove the tlink with `sched_timeout_rem_if_exist()`, pass the data directly, and wake it up
3. If the buffer is full:
   - Advance `r` by one (discard the oldest data, with wraparound handling)
4. Write to the buffer and advance `w`

**Called from:** User code (`fsnd_dtq`)

**Notes:** A forced send does not block and always succeeds. When the buffer is full, the read pointer `r` is advanced and the oldest data is overwritten.

---

### sys_ifsnd_dtq

```c
ER sys_ifsnd_dtq(W apic, ID dtqid, VP_INT data)
```

**Overview:** Force-sends to a data queue from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `data` | `VP_INT` | Data to send |

**Return value:** `E_OK`

**Processing:** Delegates to `sys_fsnd_dtq(apic, dtqid, data)`.

---

### sys_rcv_dtq

```c
ER sys_rcv_dtq(W apic, ID dtqid, VP_INT* p_data)
```

**Overview:** Receives from a data queue with blocking.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `p_data` | `VP_INT*` | Where to store the received data |

**Return value:** Same as the return value of `sys_trcv_dtq`.

**Processing:** Delegates to `sys_trcv_dtq(apic, dtqid, p_data, TMO_FEVR)`.

**Called from:** User code (`rcv_dtq`)

---

### sys_prcv_dtq

```c
ER sys_prcv_dtq(W apic, ID dtqid, VP_INT* p_data)
```

**Overview:** Receives from a data queue by polling (non-blocking).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `p_data` | `VP_INT*` | Where to store the received data |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion (receive succeeded) |
| `E_ID` | Invalid ID |
| `E_OBJ` | Data queue not created |
| `E_TMOUT` | No data |

**Processing:**
1. ID range check, existence check
2. If `w != r` (data present):
   - Read the data with `*p_data = *r`
   - Advance `r` by one (with wraparound handling)
3. If there is no data: `E_TMOUT`

**Called from:** User code (`prcv_dtq`)

---

### sys_trcv_dtq

```c
ER sys_trcv_dtq(W apic, ID dtqid, VP_INT* p_data, TMO tmout)
```

**Overview:** Receives from a data queue with a timeout.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `p_data` | `VP_INT*` | Where to store the received data |
| `tmout` | `TMO` | Timeout value |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_TMOUT` | Polling failure (with TMO_POL) |

**Processing:**
1. If `w != r` (data present):
   - Read the data from the buffer and advance `r`
2. If there is no data:
   - If `TMO_POL`, `E_TMOUT`
   - Insert the task into the receive-wait queue (`wlink_r`):
     - `TA_TFIFO` → FIFO order with `ins_fifo()`
     - Otherwise → priority order with `ins_pri()`
   - Save the destination pointer in `tsk[].p_data = p_data`
   - `TMO_FEVR` → wait forever with `sys_slp_tsk()`
   - Timeout specified → `sys_tslp_tsk()`

**Called from:** `sys_rcv_dtq`, user code (`trcv_dtq`)

**Notes:**
- The processing to receive data from send-waiting tasks (checking the send-wait queue) is commented out (`#if 0` block). In the current implementation, when the buffer is empty and there are send-waiting tasks, the data of the send-waiting tasks cannot be received.

---

### sys_ref_dtq

```c
ER sys_ref_dtq(W apic, ID dtqid, T_RDTQ* pk_rdtq)
```

**Overview:** References the state of a data queue.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `dtqid` | `ID` | Data queue ID |
| `pk_rdtq` | `T_RDTQ*` | Where to store the reference information |

T_RDTQ structure:

```c
typedef struct t_rdtq {
    ID      stskid;     /* task ID at the head of the send-wait queue */
    ID      rtskid;     /* task ID at the head of the receive-wait queue */
    UINT    sdtqcnt;    /* number of data items in the buffer */
} T_RDTQ;
```

**Return value:** `E_OK`, `E_ID`, `E_NOEXS`

**Processing:**
1. ID range check, existence check
2. If the send-wait queue is empty, set `stskid = TSK_NONE`; otherwise set the ID of the first task
3. If the receive-wait queue is empty, set `rtskid = TSK_NONE`; otherwise set the ID of the first task
4. Set the number of data items in the buffer in `sdtqcnt`

## Supplementary Notes

### Ring Buffer Management Method

The ring buffer pointers `r` and `w` are of type `VW` (`unsigned long*`), and are managed as word pointers rather than byte addresses. The wraparound check for the pointers is done as follows:

```c
if (next_w >= (VW)dtq[dtqid].dtq + dtq[dtqid].dtqcnt) {
    next_w = (VW)dtq[dtqid].dtq;
}
```

Through the cast to type `VW` and the arithmetic, it cycles over `dtqcnt` words.

### Empty and Full Checks for the Buffer

- **Empty**: `w == r`
- **Full**: `the wrapped value of (w + 1) == r` (because one entry is used as a sentinel, the actual number of storable entries is `dtqcnt - 1`)

### Direct Data Handoff Between Send-Waiting and Receive-Waiting Tasks

When a send is performed while a receive-waiting task exists, the data is written directly to the task's `p_data` pointer without going through the buffer. This avoids unnecessary copying and buffer operations.

### Usage Example in the Demo

Used in the keyboard input demo. The keyboard interrupt handler (`key_intr`) sends key codes to a data queue with `ipsnd_dtq()`, and `kbd_task` (Task 4) receives the data with `rcv_dtq()` and displays it on the VGA.

### Limitations

- `sys_trcv_dtq`: receiving data from send-waiting tasks is commented out (`#if 0` block)
- Mutual exclusion is protected at the caller by the Big Kernel Lock (`kernel_lk`) (same as semaphores and event flags)

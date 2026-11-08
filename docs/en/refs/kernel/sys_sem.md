# sys_sem -- Semaphore Management System Calls

Target files: `kernel/sys_sem.c`, `kernel/sys_sem.h`

## Overview

Implementation of the semaphore management system calls based on the Micro ITRON v4.0.0 specification. Provides the operations to create, delete, signal, wait on, poll, wait with timeout on, and reference semaphores.

This file also implements the wait-queue helper functions (`ins_fifo`, `ins_pri`, `wlink_ins`, `wlink_rem`, `wlink_change`, `wlink_dump`) that are used in common by kernel objects other than semaphores as well (event flags, data queues, etc.).

All public functions take `W apic` (APIC ID, already normalized to 0 or 1) as the first argument.

## Constants and Macros

Semaphore attributes (`include/itron.h`):

| Constant | Value | Meaning |
|------|-----|------|
| `TA_TFIFO` | 0x00 | Manage the wait queue in FIFO order |
| `TA_TPRI` | 0x01 | Manage the wait queue in task priority order |

Configuration limits (`include/config.h`):

| Constant | Value |
|------|-----|
| `MAX_SEMID` | 16 |
| `TMAX_MAXSEM` | 65535 |

## Global Variables

| Variable | Type | Defined in | Description |
|------|-----|----------|------|
| `sem[]` | `T_SEM[MAX_SEMID]` | `kernel/val.h` (extern) | Array of semaphore control blocks |
| `kernel_lk` | `unsigned long` | `kernel/sched.h` (extern) | Big Kernel Lock (already acquired by the caller) |

### T_SEM Structure (kernel/types.h)

```c
typedef struct t_sem {
    T_LINK      wlink;      /* wait queue (doubly linked list) */
    ATR         sematr;     /* semaphore attribute (TA_TFIFO / TA_TPRI) */
    UINT        isemcnt;    /* initial semaphore count */
    UINT        maxsem;     /* maximum semaphore count */
    UINT        semcnt;     /* current semaphore count */
    STAT        act;        /* active state (0: not created, 1: created) */
} T_SEM;
```

### wlink2tsk Macro

```c
#define wlink2tsk(wlink_ptr) (T_TSK*)((char*)wlink_ptr - sizeof(T_LINK))
```

Computes back, from a pointer to a wait-queue link (`wlink`), the pointer to the `T_TSK` structure that contains it. This assumes that `wlink` is placed right after `plink` in the `T_TSK` structure.

## Function Reference

### sem_init

```c
void sem_init(void)
```

**Overview:** Initializes all semaphore control blocks.

**Arguments:** None

**Return value:** None

**Processing:**
1. Iterate from `sem[0]` to `sem[MAX_SEMID]`
2. Initialize each semaphore's `wlink` to self-referencing (empty list)
3. Set `act` to 0 (not created)

**Called from:** `itron_init()` (at kernel initialization)

**Notes:** The loop range is `i <= MAX_SEMID`, and index 0 is also initialized. Semaphore IDs start at 1, but index 0 is also initialized for safety.

---

### sys_cre_sem

```c
ER sys_cre_sem(W apic, ID semid, T_CSEM* pk_csem)
```

**Overview:** Creates a semaphore.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID (1-MAX_SEMID) |
| `pk_csem` | `T_CSEM*` | Semaphore creation information packet |

T_CSEM structure:

```c
typedef struct t_csem {
    ATR     sematr;     /* semaphore attribute */
    UINT    isemcnt;    /* initial count */
    UINT    maxsem;     /* maximum count */
} T_CSEM;
```

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID (out of range) |
| `E_OBJ` | Already created |

**Processing:**
1. ID range check (1-MAX_SEMID)
2. If `act != 0`, `E_OBJ`
3. Set `act = 1`
4. Set `sematr`
5. Initialize both `semcnt` and `isemcnt` with `pk_csem->isemcnt`
6. Set `maxsem`

**Precondition:** caller holds `kernel_lk`

**Called from:** User code (`cre_sem`)

---

### sys_acre_sem

```c
ER_ID sys_acre_sem(W apic, T_CSEM* pk_csem)
```

**Overview:** Creates a semaphore by automatically assigning a free semaphore ID.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `pk_csem` | `T_CSEM*` | Semaphore creation information packet |

**Return value:** The assigned ID (positive value) or an error code

**Processing:**
1. Scan from `sem[1]` to `sem[MAX_SEMID]` looking for an unused entry with `act == 0`
2. If one is found, delegate creation to `sys_cre_sem(apic, i, pk_csem)`
3. On success, return the assigned ID
4. If no free entry is found, return an error

---

### sys_del_sem

```c
ER sys_del_sem(W apic, ID semid)
```

**Overview:** Deletes a semaphore. If there are waiting tasks, all of them are woken up with `E_DLT`.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Semaphore not created |

**Processing:**
1. ID and existence check
2. Scan the wait queue, and for every waiting task:
   - Remove the tlink from the timeout queue with `sched_timeout_rem_if_exist()`
   - Change `tskstat` to `TTS_RDY`
   - Set the syscall return value with `proc_set_return_value(t->proc, E_DLT)`
   - Insert into the ready queue with `sched_ins()`
3. Reset the wait queue to empty
4. Set `act = 0`

**Called from:** User code (`del_sem`)

**Notes:** The error notification to waiting tasks is written into the EAX slot of the pt_regs frame by `proc_set_return_value()`, so it is reflected as the syscall return value at `RESTORE_ALL` time.

---

### sys_sig_sem

```c
ER sys_sig_sem(W apic, ID semid)
```

**Overview:** Issues a signal (resource return) to a semaphore.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Semaphore not created |
| `E_QOVR` | Count limit exceeded (`semcnt + 1 > maxsem`) |

**Processing:**
1. ID and existence check
2. If `semcnt + 1 > maxsem`, overflow
4. If a waiting task exists (`wlink.next != &wlink`):
   - Remove the tlink from the timeout queue with `sched_timeout_rem_if_exist()`
   - Change the first task to `TTS_RDY`
   - Insert into the ready queue with `sched_ins()`
   - Set the return value with `proc_set_return_value(t->proc, E_OK)`
   - Remove from the wait queue with `wlink_rem()`
5. If there is no waiting task: increment `semcnt`

**Called from:** User code (`sig_sem`)

**Notes:** If there is a waiting task, the resource is handed over directly without incrementing the count. This is the semaphore behavior of the ITRON specification.

---

### sys_isig_sem

```c
ER sys_isig_sem(W apic, ID semid)
```

**Overview:** Issues a signal to a semaphore from an interrupt handler.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |

**Return value:** `E_OK`

**Return value:** Same as the return value of `sys_sig_sem`.

**Processing:** Delegates to `sys_sig_sem(apic, semid)`.

**Called from:** An API intended to be called from within an ISR.

---

### sys_wai_sem

```c
ER sys_wai_sem(W apic, ID semid)
```

**Overview:** Acquires a semaphore resource, waiting forever.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |

**Return value:** Same as the return value of `sys_twai_sem`.

**Processing:** Delegates to `sys_twai_sem(apic, semid, TMO_FEVR)`.

**Called from:** User code (`wai_sem`)

---

### sys_pol_sem

```c
ER sys_pol_sem(W apic, ID semid)
```

**Overview:** Acquires a semaphore resource by polling (non-blocking).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion (resource acquired successfully) |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Semaphore not created |
| `E_TMOUT` | No resource (semaphore count is 0) |

**Processing:**
1. ID and existence check
2. If `semcnt == 0`, `E_TMOUT`
3. If `semcnt > 0`, decrement `semcnt`

**Called from:** User code (`pol_sem`)

**Notes:** In the demo, Task 2 and Task 3 use `pol_sem` to perform cross-CPU mutual exclusion with a binary semaphore. This choice avoids the problem where, with the blocking `wai_sem`, the only task on a CPU gets blocked.

---

### sys_twai_sem

```c
ER sys_twai_sem(W apic, ID semid, TMO tmout)
```

**Overview:** Acquires a semaphore resource with a timeout.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |
| `tmout` | `TMO` | Timeout value (TMO_FEVR: wait forever, TMO_POL: polling) |

**Return value:**

| Value | Meaning |
|-----|------|
| `E_OK` | Normal completion (resource acquired successfully) |
| `E_ID` | Invalid ID |
| `E_NOEXS` | Semaphore not created |
| `E_TMOUT` | Timeout or polling failure |

**Processing:**
1. ID and existence check
2. If `semcnt == 0` (no resource):
   - If `TMO_POL`, `E_TMOUT` immediately
   - If `sematr == TA_TFIFO`, insert into the wait queue in FIFO order with `ins_fifo()`
   - Otherwise (`TA_TPRI`), insert into the wait queue in priority order with `ins_pri()`
   - If `TMO_FEVR`, wait forever with `sys_slp_tsk()`
   - If a timeout is specified, wait with a timeout with `sys_tslp_tsk()`
   - After returning from the wait, return `E_TMOUT`
4. If `semcnt > 0`: decrement `semcnt`

**Called from:** `sys_wai_sem`, user code (`twai_sem`)

**Notes:** When the task is woken up normally from the wait, `E_OK` is written into the EAX slot of the pt_regs frame by `proc_set_return_value()` inside `sys_sig_sem`, so the `E_TMOUT` here is overwritten.

---

### sys_ref_sem

```c
ER sys_ref_sem(W apic, ID semid, T_RSEM* pk_rsem)
```

**Overview:** References the state of a semaphore.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `apic` | `W` | APIC ID |
| `semid` | `ID` | Semaphore ID |
| `pk_rsem` | `T_RSEM*` | Where to store the reference information |

T_RSEM structure:

```c
typedef struct t_rsem {
    ID      wtskid;     /* task ID at the head of the wait queue */
    UINT    semcnt;     /* current semaphore count */
} T_RSEM;
```

**Return value:** `E_OK`, `E_ID`, `E_NOEXS`

**Processing:**
1. If the wait queue is empty, set `wtskid = TSK_NONE`; otherwise set the ID of the first task
3. Set `semcnt`

**Called from:** User code (`ref_sem`)

---

## Wait-Queue Helper Functions

The following functions are implemented in `sys_sem.c`, but they are general-purpose functions declared in `sys_sem.h` and also used by other kernel objects such as event flags and data queues.

### ins_fifo

```c
void ins_fifo(T_LINK* base, T_LINK* wlink)
```

**Overview:** Inserts an element at the tail of a doubly linked list (FIFO order).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `base` | `T_LINK*` | Head of the list (sentinel node) |
| `wlink` | `T_LINK*` | Element to insert |

**Processing:**
1. Find the tail of the list (scan until `base->next == base_sav`)
2. Insert `wlink` right after the tail

**Notes:** Assumes the spinlock has already been acquired by the caller.

---

### ins_pri

```c
void ins_pri(T_LINK* base, T_LINK* wlink)
```

**Overview:** Inserts an element into a doubly linked list in priority order.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `base` | `T_LINK*` | Head of the list (sentinel node) |
| `wlink` | `T_LINK*` | Element to insert |

**Processing:**
1. Get the priority of the task being inserted with `wlink2tsk()`
2. Scan the list from the head and find a task with a lower priority than its own (larger number)
3. Insert `wlink` right before it

**Notes:** The smaller the priority number, the higher the priority. For the same priority, the element is inserted behind (FIFO order).

---

### wlink_ins

```c
void wlink_ins(T_LINK* base, T_LINK* wlink)
```

**Overview:** Inserts an element at the head of a list (right after base).

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `base` | `T_LINK*` | Node before the insertion position |
| `wlink` | `T_LINK*` | Element to insert |

**Processing:** Inserts `wlink` between `base` and `base->next`.

---

### wlink_rem

```c
void wlink_rem(T_LINK* wlink)
```

**Overview:** Removes an element from a list.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `wlink` | `T_LINK*` | Element to remove |

**Processing:** Connects the nodes before and after `wlink` directly, excluding `wlink` from the list.

---

### wlink_change

```c
void wlink_change(T_LINK* wlink, T_LINK* wlink2)
```

**Overview:** Swaps the links of two list elements.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `wlink` | `T_LINK*` | Element 1 |
| `wlink2` | `T_LINK*` | Element 2 |

**Processing:** Swaps the `prev`/`next` pointers of the two elements.

**Notes:** Swapping adjacent elements may corrupt the links. Care is needed when using it.

---

### wlink_dump

```c
void wlink_dump(T_LINK* base)
```

**Overview:** Prints the contents of a wait queue for debugging.

**Arguments:**

| Argument | Type | Description |
|------|-----|------|
| `base` | `T_LINK*` | Head of the list (sentinel node) |

**Processing:** Scans the list and prints the address of each node with `printk`.

## Supplementary Notes

### Mutual Exclusion

All semaphore operations are protected by the Big Kernel Lock (`kernel_lk`). `kernel_lk` has already been acquired by the caller (`c_intr_syscall`, etc.), and the semaphore functions do not perform any lock operations. When entering a wait, `sys_slp_tsk()` is called internally, but since `kernel_lk` is already held, no lock nesting occurs.

### Wait Queue and Wakeup Mechanism

When entering a wait state on a semaphore, the task's `wlink` is inserted into the wait queue, and then `sys_slp_tsk()` / `sys_tslp_tsk()` is called to block the task. Wakeup is done inside `sys_sig_sem()` by writing the system call return value into the EAX slot of the pt_regs frame with `proc_set_return_value()`.

### Usage Example in the Demo

Using a binary semaphore (initial count 1, maximum count 1), Task 3 on CPU 0 and Task 2 on CPU 1 perform exclusive access to `shared_count` with `pol_sem`.
